/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\atc.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/atc.h (50920 bytes). Not our work. Used under the permission recorded
 * in sim/CONTRACT.md. The only change is this header.
 *
 * Application Task Characterization: the ACE/AppRun task and action API. 91 of the
 * reference's 172 .pr.c reach it transitively, through apptrack.h, aps.h, appy_types.h,
 * gna_ace_api.h, gna_ace_support_v3.h, ace_flows_compute.h, appy_aps.h, gna_aed.h and
 * gna_ace_ets_support.h. No .pr.c includes it directly.
 */
/*** atc.h ****/
/*** External declarations for Application Task Characterization (ATC) API ***/
/*** For use by the OPNET users.	 										***/

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

/* C-preprocessor commands to prevent multiple includes */
/* of the same header file.								*/
#ifndef HEADER_FILE_atc_h
#define HEADER_FILE_atc_h


/***** Includes *****/

#ifndef HDR_VOS_H
#include "vos.h"
#endif
#ifndef HDR_PRG_H
#include "prg.h"
#endif
#ifndef HDR_PRG_LIST_FUNCS_H
#include "prg_list_funcs.h"
#endif
#ifndef HDR_PRG_STRING_HASH_FUNCS_H
#include "prg_string_hash_funcs.h"
#endif
#ifndef HDR_OSYS_RANDOM_H
#include <osys_random.h>
#endif

EXTERN_C_BEGIN

/***** Constants *****/
#define ATCC_FLOWS_TCP_MSS_SIZE_BYTES		1460
#define ATCC_TCP_ACK_TICK_TIME				0.2

/***** Macros *****/

/***** Typedefs *****/
/* shendricks 10/5/2K: add network media type to ATC file */


typedef enum
    {
	ETHERNET	= 0,
	TOKEN_RING	= 1,
	NETWORK_ARCNET = 2,
	NETWORK_STARLAN	= 3,
	NETWORK_PCNW = 4,
	NETWORK_LOCALTALK = 5,
	NETWORK_ZNET = 6,
	NETWORK_SYNCHRO	= 7,
	NETWORK_ASYNC = 8,
	FDDI		= 9,
	FRAME_RELAY	= 10,
	CISCO_HDLC	= 11,
	UNKNOWN		= 15
	} AtcT_Network_Media_Type;	

/*************************************************************************************************/
/* The following typedefs are opaque to the client; the client should not rely on the			 */
/* internals of these structures.																 */
/*************************************************************************************************/

typedef enum
	{
		AtcC_Task_Handle_Magic_Num = 456
	} AtcT_Task_Handle_Magic_Num;

typedef struct
	{
	AtcT_Task_Handle_Magic_Num 	magic_number;
	int							nonshared_task_validation; 
	struct AtcT_Nonshared_Task*	nonshared_task_ptr;
	} AtcT_Task_Handle;

typedef struct
	{
	int action_index; 	/* ATCC_INT_INVALID if invalid */
	AtcT_Task_Handle task_handle;
	} AtcT_Action_Handle;

typedef enum
	{
		AtcC_Arg_Handle_Magic_Num = 789
	} AtcT_Arg_Handle_Magic_Num;

typedef struct
	{
	AtcT_Arg_Handle_Magic_Num	magic_number;
	struct AtcT_Arg*			arg_ptr;
	} AtcT_Arg_Handle;


/*************************************************************************************************/
/* The following typedefs are visible to the client.											 */
/*************************************************************************************************/

#define ATCC_NIL 	VOSC_NIL

#define ATCC_INT_INVALID -1

#define ATCC_DBL_INVALID -1.0

/*	psukumar: 04/20/04	*/
/*	Used by the client in the Python code to indicate that he does not know	*/
/*	the index of the connection to be used by a message send.				*/
#define	ATCC_CONN_ID_DEFAULT -1

/*	psukumar: 06/23/04	*/
#define	ATCC_CONN_ID_INVALID -2

#define	ATC_ATC_MODEL_EXT	".atc.m"
#define	ATC_AE_MODEL_EXT	".aed.m"

/* The tier ID of the sniffer. 					*/
/* This is only useful in a call to 		 	*/
/* atc_task_tier_pair_tx_prop_get ().			*/
/* This constant (and the concept of the 		*/
/* sniffer's tier id) be removed in a future 	*/
/* version when ACE is capable of importing		*/
/* from multiple packet trace files.			*/				
enum
	{
	AtcC_Tier_Index_Sniffer = -1
	};

/* atc_task_tier_shared_segment_get() returns				*/
/* an identify. Each shared segment has a unique			*/
/* identify which is > 0.  atc_task_tier_shared_segment_get	*/
/* will return the following constant for any segment		*/
/* which is not shared (that is, for any segment which has	*/
/* only 1 tier).											*/
enum
	{
		AtcC_Segment_Non_Shared = -1,
		AtcC_Segment_Invalid	= -2,
		AtcC_Segment_Unknown	= -3,
		AtcC_Segment_Greater	= -4
	};


typedef enum VosT_Fun_Status	AtcT_Compcode;

#define AtcC_Compcode_Failure	VOSC_FAILURE
#define AtcC_Compcode_Success	VOSC_SUCCESS

typedef enum
	{
		AtcC_Action_Invalid = -1,
		AtcC_Action_Connection_Open,
		AtcC_Action_Connection_Close,
		AtcC_Action_Msg_Send,
		AtcC_Action_Wait,
		AtcC_Action_Final_Response,
		AtcC_Action_Done,

		/*	psukumar: 04/09/2004	*/
		AtcC_Action_Py_Exec,
		AtcC_Action_Abort
	} AtcT_Action_Type;

typedef enum
	{
	AtcC_Action_Stage_End,
	AtcC_Action_Stage_Start,
	AtcC_Action_Stage_Both	/*	psukumar: 04/20/04.	*/
							/*	Used when canceling child tasks.	*/
	} AtcT_Action_Stage;

/*	Enumeration to indicate message statuses.	*/
typedef enum
	{
	AtcC_Msg_Status_Msg_Unsent,
	AtcC_Msg_Status_Msg_Sent,
	AtcC_Msg_Status_Msg_Received,
	AtcC_Msg_Status_Unknown
	} AtcT_Msg_Status;


/*	Distribution type enumerations.	*/
typedef enum
	{
	AtcC_Dist_None = -1,

	AtcC_Dist_Exponential = 0,
	AtcC_Dist_Uniform,
	AtcC_Dist_Normal,
	AtcC_Dist_Pareto,

	/*	psukumar: 11/2/05	*/
	/*	New custom distribution used in web service models.	*/
	AtcC_Dist_Custom,

	AtcC_Dist_Types_Count

	} AtcT_Dist_Type;


/*	Allowed attribute types.	*/
typedef enum
	{
	AtcC_Attr_Int,
	AtcC_Attr_Dbl,
	AtcC_Attr_Str,
	AtcC_Attr_Action //cmaru 12/05/05
	} AtcT_Attr_Type;

/*	Attribute structures.	*/
typedef union
	{
	int		attr_int;
	double	attr_double;
	char*	attr_str;
	AtcT_Action_Handle*   attr_action; //cmaru 12/05/05  
	} AtcT_Attr_Union;

typedef struct
	{
	char*		name;
	AtcT_Attr_Type	type;
	AtcT_Attr_Union	val;
	char*			description;
	} AtcT_Attribute;

/* Feedback request types */
typedef enum
	{
	AtcC_Feedback_Req_Invalid,
	AtcC_Feedback_Req_Msg_Send,
	AtcC_Feedback_Req_Msg_Receive,
	AtcC_Feedback_Req_Timer,
	AtcC_Feedback_Req_Timeout,
	AtcC_Feedback_Req_Final_Response,
	AtcC_Feedback_Req_Server_Job
	} AtcT_Feedback_Req_Type;


/*	Feedback types	*/
typedef enum
	{
	AtcC_Feedback_Invalid,
	AtcC_Feedback_Msg_Sent,
	AtcC_Feedback_Msg_Received,
	AtcC_Feedback_Global_Timeout_Failure,
	AtcC_Feedback_Action_Timeout_Success,
	AtcC_Feedback_Action_Timeout_Failure,
	AtcC_Feedback_Timer_Expired,
	AtcC_Feedback_Final_Response,
	AtcC_Feedback_Server_Job
	} AtcT_Feedback_Type;


/**  Structures related to the network data estimation (A2F, P2F, QP) **/
typedef struct _AtcT_Atf_Daisy_Chain 	_AtcT_Atf_Daisy_Chain;
typedef struct _AtcT_Atf_Message 		_AtcT_Atf_Message;
	
typedef struct _AtcT_Atf_Message
	{
	AtcT_Action_Handle  msg_atc_action_hndl;
	double				send_time;
	_AtcT_Atf_Message*	    prev_msg_ptr;
	_AtcT_Atf_Message*		next_msg_ptr;
	_AtcT_Atf_Daisy_Chain*  daisy_chain_ptr;
	} AtcT_Atf_Message;

typedef struct _AtcT_Atf_Daisy_Chain
	{
	AtcT_Atf_Message*		zeroth_msg_ptr;
	AtcT_Atf_Message*		last_msg_ptr;
	int					num_conns;
	int					num_msgs;
	} AtcT_Atf_Daisy_Chain;

typedef struct
	{
	AtcT_Atf_Message*		zeroth_msg_ptr;
	AtcT_Atf_Message*		last_msg_ptr;
	int					num_msgs;
	int					conn_id;
	} AtcT_Atf_Conn_Specific_Daisy_Chain;

	
typedef struct AtcT_Atf_Daisy_Chains_Per_Conn
	{
	AtcT_Atf_Conn_Specific_Daisy_Chain**	conn_specific_daisy_chain_array;
	int									num_conns;
	} AtcT_Atf_Daisy_Chains_Per_Conn;


/***** Procdecs *****/

/** PURPOSE: Loads in an Application Task Characterization (ATC).  Creates a task handle which 	**/
/** 	contains information representing the application task.  You must call this 	   		**/
/** 	procedure for each new instance of an application task.  								**/
/** REQUIRES: name of the application task tfile (this does not include path or extension).		**/
/** EFFECTS: Each ATC model is read only once, but the proc creates a new handle for every 		**/
/** 	new instance of the ATC.																**/
/** RETURN VALUES: Creates and returns a task handle which contains information representing 	**/
/** 	the application task.  You pass the handle into other procs in the ATC API.				**/
/** 	If the ATC model file does not exist, a recoverable error is generated and an invalid	**/
/**		handle is returned.	Handles are returned by value (this procedure does not allocate		**/
/** 	memory for the handle).																 	**/
AtcT_Task_Handle
atc_task_create (const char* atc_model);

/* Jstrohm 1-25-2002: create_nocache is to be used when you don't want to look	*/
/* in the cache for the file, but rather force it to read from disk.						*/
AtcT_Task_Handle
atc_task_create_nocache (const char *atc_model);


/** PURPOSE: Enables you to verify that a task handle is valid. This is only necessary after	**/
/** 	an atc_task_load (); otherwise, it is useful for debugging and checking for errors in 	**/
/** 	the users code.																			**/
/** REQUIRES: none.																				**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: AtcC_Compcode_Success if valid, AtcC_Compcode_Failure if not valid.			**/
AtcT_Compcode
atc_task_valid (AtcT_Task_Handle task);


/** PURPOSE: provide you with a mechanism to associate state defined by you with an instance	**/
/** 	of an application task.																	**/
/** REQUIRES: a valid task handle.																**/
/** EFFECTS: Any task handle for that instance of the application task will return the 			**/
/**		this state from atc_task_state_get.														**/
/** RETURN VALUES: AtcC_Compcode_Success if handle is valid, AtcC_Compcode_Failure if not valid.**/
AtcT_Compcode
atc_task_state_set (AtcT_Task_Handle task, void * state_ptr);


/** PURPOSE: provide you with a mechanism to get the state defined by you and associated with 	**/
/** 	an instance	of an application task via atc_task_state_set.								**/
/** REQUIRES: a valid task handle.																**/
/** EFFECTS: Any task handle for that instance of the application task will return the 			**/
/**		this state from atc_task_state_get.														**/
/** RETURN VALUES: AtcC_Compcode_Success if handle is valid, AtcC_Compcode_Failure if not valid.**/
/** NOTE: see NOTE with atc_task_tier_done.														**/
void *
atc_task_state_get (AtcT_Task_Handle task);

/* PURPOSE: Provides a fast way to get a list of the tiers in a trace.  This function		*/
/* takes care of opening and closing the trace, and only reads part of the ATC file,		*/
/* so it is significantly faster than loading the trace and getting the tiers yourself.	*/
/* RETURNS: A PrgT_List of char *'s.  The caller is responsible for de-allocating the		*/
/* list as well as the char *'s in that list.																						*/
PrgT_List *
atc_task_tiers_get (const char *atc_model);

int
atc_task_action_count_get (AtcT_Task_Handle task);

AtcT_Action_Handle
atc_task_action_get_by_index (AtcT_Task_Handle task, int action_index);

int
atc_task_tier_shared_segment_get (AtcT_Task_Handle task, int tier_index);

AtcT_Compcode
atc_task_tier_pair_tx_prop_get (AtcT_Task_Handle task, int tier_1_index, int tier_2_index,
	double* tx_speed_ptr, double* prop_delay_ptr);

/** PURPOSE: Notifies the ATC package that a particular tier is done.  This enables the ATC		**/
/**		package to free resources; it also enables you to know 									**/
/**		when all tiers are done with a task instance so that									**/
/**		you can free your own resources associated with a task (see EFFECTS and NOTE below). 	**/
/** REQUIRES: a valid task handle task_index.  Valid task_indices range from 0 to 				**/
/**		atc_task_tier_count_get () - 1;															**/
/** EFFECTS: Once all tiers have used this procedure to notify that they are done, all			**/
/**		internal resources in the ATC package associated with this instance of the task			**/
/** 	will be freed.  At that point, all task handles for that instance of the task			**/
/** 	will become invalid.  																	**/
/** RETURN VALUES: AtcC_Compcode_Success if arguments are valid, AtcC_Compcode_Failure if 		**/
/** not valid.																					**/
/** NOTE: if you have used atc_task_state_set to associate resources allocated by you with		**/
/** 	a particular instance of a task, you can call atc_task_valid after calling				**/
/**		atc_task_tier_done.  If atc_task_valid returns not valid, then you know that all the	**/
/**		tiers are done with this instance of a task, which means you may want to free the 		**/
/**    	resources you allocated for for this instance of the task.								**/
AtcT_Compcode
atc_task_tier_done (AtcT_Task_Handle task, int tier_index);


/** PURPOSE: Supplies the total number of tiers which partake in this ATC.						**/
/** REQUIRES: a valid task handle.																**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid handle is passed in, a recoverable error is generated and  	**/
/** 	ATCC_INT_INVALID is returned.															**/
int
atc_task_tier_count_get (AtcT_Task_Handle task);


/** PURPOSE: Maps from a tier index to a tier name.												**/
/** REQUIRES: a valid task handle. tier indexes range from 0 to atc_num_tiers_get() - 1			**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid handle or an out-of-range tier_index is passed in, 			**/
/** 	a recoverable error is generated and NULL is returned.	You must not dealloc			**/
/** 	return value.																			**/
const char*
atc_task_tier_name_get (AtcT_Task_Handle task, int tier_index);


/** PURPOSE: Maps from a tier name to a tier index.												**/
/** REQUIRES: a valid task handle. 																**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid handle or tier_name is passed in, 								**/
/** 	a recoverable error is generated and ATCC_INT_INVALID is returned.	Valid tier indexs 	**/
/** 	range from 0 to atc_num_tiers_get() - 1.												**/
int																
atc_task_tier_index_get (AtcT_Task_Handle task, const char* tier_name); 


/** PURPOSE: Returns the number of tier pairs present in the ATC file.                          **/
/** REQUIRES: A valid task handle.                                                              **/
/** EFFECTS: none.                                                                              **/
/** RETURN VALUES: Returns number of tier pairs that are present in the ATC file, this will     **/
/**   correspond to the number of tier pairs that have actions associated with them.            **/
int
atc_task_tier_pair_count_get (AtcT_Task_Handle task);


/** PURPOSE: For looping over tier pairs and getting the source and destination id of each pair **/
/** REQUIRES: A valid task handle.                                                              **/
/** EFFECTS: none.                                                                              **/
/** RETURN VALUES: Returns success or failure with the compcode, and on success fills in the    **/
/**    values for the two tier ids which make up the pair.                                      **/
AtcT_Compcode
atc_task_tier_pair_get (AtcT_Task_Handle task, int index, int * tier_id_0, int * tier_id_1, 
	double * bandwidth, double * prop_delay);

/** PURPOSE: In order to iterate over all the connections w/ atc_task_conn_get(), this proc		**/
/** 	 supplies the total number of connections in an ATC.						 			**/
/** REQUIRES: a valid task handle. 																**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid handle is passed in, 											**/
/** 	a recoverable error is generated and ATCC_INT_INVALID is returned.						**/
int
atc_task_conn_count_get (AtcT_Task_Handle task);


/** PURPOSE: Enables you to iterate over all the connection open actions in an ATC.	This		**/
/** 	is useful if you want to rearrange the ordering of connections.	Also, 					**/
/**		message send actions have a conn_index attribute, which enables you to get 	 	 		**/
/**		connection information for any message send.											**/
/** REQUIRES: a valid task handle. 																**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: Returns the connection open action handle.									**/
/**		If an invalid handle or conn_index is passed in,										**/
/** 	a recoverable error is generated and an invalid handle is returned.	Valid conn_indexes 	**/
/** 	range from 0 to atc_task_conn_open_count_get() - 1.										**/
AtcT_Action_Handle
atc_task_conn_get (AtcT_Task_Handle task, int conn_index);


/** PURPOSE: Returns the Network Media Type for the ATC file. 	**/
/** REQUIRES: a valid task handle. 								**/
/** EFFECTS: none.												**/
/** RETURNS: the media type (Ethernet, Token Ring, etc. 		**/
AtcT_Network_Media_Type
atc_task_media_type_get (AtcT_Task_Handle task);




/*************************************************************************************************/
/*************************************************************************************************/
/** ATC ACTIONS OVERVIEW																		**/
/**	The ATC model contains a representation of "actions" which occur as part of an application	**/
/** task. There are several types of actions: a "message send", a "connection open", etc. Each 	**/
/** action has certain attributes (ex: a "message send" action has a "message size" attribute).	**/
/** Actions depend on other actions.  An action won't occur until the action it depends on		**/
/** has occurred (ex: if a "message send" action depends on a "connection open" action, the 		**/
/** "message send" action won't occur until the "connection open" action has occurred).			**/
/** If action Y depends on action X, we say that action Y is the "child" action of action X,	**/
/** and action X is the "parent" action of action Y.											**/
/**																								**/
/** GENERATING ACTIONS																			**/
/** Given an action X, the general work flow is to do whatever is needed to process action X	**/
/** (ex: send an actual packet for a "message send" action), then check for any child actions	**/
/** which depend on the start of action X, then process those child actions.  Upon completion 	**/
/** of action X (ex: the receipt of the packet at another tier), you must then check if any		**/
/** child actions depend on the completion of action X and process those child	 				**/
/** actions.																					**/
/**																								**/
/** ACTION GENERATING PROCEDURES																**/
/** To start off, you must get the first action with atc_task_first_action_get ().				**/
/** Check the number of action X's children with atc_action_child_count_get (), and				**/
/** get those child actions with atc_action_child_get (). NOTE: the 2 "action_child" procedures **/
/** get the child actions for an action X; therefore, you need to have that particular			**/
/** action handle X when getting the child actions (ex: if you send a packet for a 				**/
/** "message send" action X, you typically will send the action handle X with that packet.)		**/
/**																								**/
/** ACTION INFO PROCEDURES																		**/
/** There are also several procedures for														**/
/** getting information about a particular action (ex: atc_action_type_get (), 					**/
/** atc_action_tier_get (), atc_action_attr_get (), etc.)										**/
/*************************************************************************************************/
/*************************************************************************************************/


/** PURPOSE: Gets the first action for a ATC. Typically this is done so that you can start		**/
/** 	the ATC by processing this first action, and then processing all actions which 			**/
/**		depend on it.																			**/
/** REQUIRES: a valid task handle. 																**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid task handle is passed in,		 								**/
/** 	a recoverable error is generated and an invalid action handle is returned.				**/
/**		Handles are returned by value (this procedure does not allocate							**/
/** 	memory for the handle).																 	**/
/** NOTE: you should not assume any particular tier is always the src of every ATC's 			**/
/** 	first action. (ex: the first tier won't always initate an ATC; a middle tier might		**/
/**		initiate an ATC).																		**/
AtcT_Action_Handle
atc_task_first_action_get (AtcT_Task_Handle task);


/** PURPOSE: Given an action handle X, returns the number of actions which depend on action X.	**/
/** 	parent_action_stage indicates if the children depend on the start or end of parent_action. **/
/**		If parent_action_stage is AtcC_Action_Stage_Start, this procedure returns the number	**/
/** 	of action which depend on the start of parent_action.  									**/
/**		If parent_action_stage is AtcC_Action_Stage_End, this procedure returns the number		**/
/** 	of action which depend on the completion of parent_action.  							**/
/** REQUIRES: a valid action handle. 															**/
/** EFFECTS: Notifies the ATC package that parent_action has started or completed.				**/
/**		This implies that you must only call this procedure once with a particular				**/
/**		previous_action handle and AtcC_Action_Depends_On_Start, and only once with a 			**/
/**		particular previous_action handle and AtcC_Action_Depends_On_End.						**/
/** RETURN VALUES: If an invalid action handle is passed in,		 							**/
/** 	a recoverable error is generated and ATCC_INT_INVALID is returned.							**/
int
atc_action_child_count_get (AtcT_Action_Handle parent_action, AtcT_Action_Stage parent_action_stage);


/** PURPOSE: Given an action handle X, returns the N'th action which depends on action X.		**/
/**		If depends_on is AtcC_Action_Depends_On_Start, this procedure returns the N'th			**/
/** 	action which depends on the start of previous_action.  									**/
/**		If depends_on is AtcC_Action_Depends_On_End, this procedure returns the N'th			**/
/** 	action which depends on the completion of previous_action.  							**/
/** REQUIRES: a valid action handle and action_index between 0 and 								**/
/**		atc_action_child_count_get () - 1. 														**/
/** EFFECTS: Notifies the ATC package that previous_action has started or completed.			**/
/**		This implies that you must only call this procedure once with a particular				**/
/**		previous_action handle and AtcC_Action_Depends_On_Start, and only once with a 			**/
/**		particular previous_action handle and AtcC_Action_Depends_On_End.						**/
/** RETURN VALUES: If an invalid action handle or action_index is passed in,		 			**/
/** 	a recoverable error is generated and an invalid action is returned.						**/
/**		Handles are returned by value (this procedure does not allocate							**/
/** 	memory for the handle).																 	**/
AtcT_Action_Handle
atc_action_child_get (AtcT_Action_Handle parent_action, AtcT_Action_Stage parent_action_stage, int action_index);

/* PURPOSE: Works the same way as atc_action_child_get, but does less error checking for higher performance.	*/
/* REQUIRES: That you call this function carefully and only when you know you have a valid action with children.*/
/* EFFECTS: See above.	*/

int
atc_action_child_get_fast (AtcT_Action_Handle parent_action, AtcT_Action_Stage parent_action_stage, int action_index);

int
atc_action_index_get (AtcT_Action_Handle action);


/** PURPOSE: Enables you to verify that an action handle is valid. This is not strictly			**/
/** 	needed, but is useful for debugging and handling errors in your code.					**/
/** REQUIRES: none.																				**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: AtcC_Compcode_Success if valid, AtcC_Compcode_Failure if not valid.			**/
AtcT_Compcode
atc_action_valid (AtcT_Action_Handle action);


/** PURPOSE: Returns the type of the action handle.  Additional attributes can be queried		**/
/** 	depending on the type.																	**/
/** REQUIRES: a valid action handle.															**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid action handle or action_index is passed in,		 			**/
/** 	a recoverable error is generated and ATCC_INT_INVALID is returned. Otherwise:				**/
/**			AtcC_Action_Connection_Open : the app is opening a connection.						**/
/**			AtcC_Action_Connection_Close : the app is closing a connection.						**/
/**			AtcC_Action_Msg_Send : the app is sending a message.								**/
/**			AtcC_Action_Wait : the app is waiting some time (ex: the app is processing a request).  **/
/**			AtcC_Action_Final_Response : the action has occurred which is considered the final 		**/
/**				response.  This should be use to measure response time.  (this may not be the last	**/
/**				action (ex: the user may get their final response, but middle tiers may continue to	**/
/**				exchange messages).																	**/
/**			AtcC_Action_Done : this tier has no more actions; the tier can free any resources 		**/
/**				associated with this ATC.															**/
AtcT_Action_Type
atc_action_type_get (AtcT_Action_Handle action);


/** PURPOSE: Returns the source of the action. It is important to check the source of the first	**/
/** 	action.  For other actions, this procedure may not be strictly necessary, but it 		**/
/**		can be used for error checking and for debug information.								**/
/** REQUIRES: a valid action handle.															**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid handle is passed in, 											**/
/** 	a recoverable error is generated and NULL is returned.	You must not dealloc			**/
/** 	return value.																			**/
int
atc_action_tier_get (AtcT_Action_Handle action, AtcT_Action_Stage action_stage);

/** PURPOSE: Same as the atc_action_tier_get, but does less error checking for higher		**/
/** performance.  Use when you know you have a valid action.														**/

int
atc_action_tier_get_fast (AtcT_Action_Handle action, AtcT_Action_Stage action_stage);

/** PURPOSE: Each action is part of an instance of an ATC.  This procedure enables you			**/
/** 	to access the task handle associated with an action.									**/
/** REQUIRES: a valid action handle.															**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid handle is passed in, 											**/
/** 	a recoverable error is generated and NULL is returned.									**/
/**		Handles are returned by value (this procedure does not allocate							**/
/** 	memory for the handle).																 	**/
AtcT_Task_Handle
atc_action_task_get (AtcT_Action_Handle action);


/** PURPOSE: Each msg send is part of a connection. This procedure provides a way determine		**/
/** 	which connection a msg is part of.	The return value can also be passed into			**/
/** 	atc_task_conn_open_count_get ().	 													**/
/** REQUIRES: an action which is a connection open, a connection close, or a msg send.			**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: If an invalid handle is passed in, 											**/
/** 	a recoverable error is generated and ATCC_INT_INVALID is returned.							**/
int 
atc_action_conn_index_get (AtcT_Action_Handle action);


/**	PURPOSE: This provides a way of determining a connection's protocol.						**/
/** REQUIRES: an action which is a connection open, a connection close.							**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: this can have many different values.  Common values are "TCP" and "UDP".		**/
/** 	If an invalid handle is passed in, 														**/
/** 	a recoverable error is generated and NULL is returned.	You must not dealloc			**/
/** 	return value.																			**/
const char*
atc_action_protocol_get (AtcT_Action_Handle action);

AtcT_Compcode
atc_action_robustness_info_get (AtcT_Action_Handle action, char* wb_filename_ptr, VosT_Ll_Desc *params_lptr, int check_connection);

/** PURPOSE: supplies the network delay for a wait time action.  This wait time may represent 	**/
/**		processing on a tier or other forms of delay.											**/
/** REQUIRES: a wait time action.																**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: the wait time (in seconds). If an invalid handle is passed in, 				**/
/** 	a recoverable error is generated and ATCC_DBL_INVALID is returned.						**/  
double
atc_action_network_delay_get (AtcT_Action_Handle action);


/** PURPOSE: supplies the application delay for a wait time action.  This wait time may represent **/
/**		processing on a tier or other forms of delay.											**/
/** REQUIRES: a wait time action.																**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: the wait time (in seconds). If an invalid handle is passed in, 				**/
/** 	a recoverable error is generated and ATCC_DBL_INVALID is returned.						**/  
double
atc_action_appl_delay_get (AtcT_Action_Handle action);


/** PURPOSE: supplies the msg size for a msg send action.  This wait time may represent 		**/
/**		processing on a tier or other forms of delay.											**/
/** REQUIRES: a wait time action.																**/
/** EFFECTS: none.																				**/
/** RETURN VALUES: the msg size (in bytes). If an invalid handle is passed in, 					**/
/** 	a recoverable error is generated and ATCC_INT_INVALID is returned.						**/  
int
atc_action_msg_size_get (AtcT_Action_Handle action);

/** rgehl: 5/13/04:													**/
/** PURPOSE: Provide access to the ACE application message number.	**/
int
atc_action_appl_msg_number_get (AtcT_Action_Handle action_handle);

/*	psukumar: 04/12/2004	*/
/*	ATC API Extensions		*/
/*********************************************************************************/
/*********************************************************************************/
/**	The following APIs have been added to the ATC package to support the use	**/
/**	of Python. Using Python code, the client can dynamically add actions,		**/
/**	change the size of messages, invoke new tasks, etc.							**/
/**	The new APIs fall into the following categories:							**/
/**		1. Task APIs															**/
/**		2. Action APIs															**/
/**		3. Python APIs															**/
/**		4. Other APIs															**/
/*********************************************************************************/
/*********************************************************************************/


/*********************************************************************************/
/**									Task APIs									**/
/*********************************************************************************/

/**	PURPOSE: Create a new action between the specified tiers. An API is			**/
/**				provided for each action type. Depending on the type of action,	**/
/**				the required set of parameters changes.							**/
/**	REQUIRES: Valid source and destination tier identifiers. The proper set of	**/
/**				parameters depending on the type of action being created.		**/
/**	EFFECTS: Create a new action between the specified tiers. Adds the action	**/
/**				to the override action array. If this is the first action		**/
/**				between the two tiers, updates the tier pair descriptions.		**/
/**				It also increments the highest_action_index value.				**/
/**	RETURN VALUES: A handle to the newly created action.						**/

AtcT_Action_Handle
atc_task_action_open_create (AtcT_Action_Handle parent_action_handle, const char* src_tier_name, 
							 const char* dest_tier_name, AtcT_Action_Stage parent_action_stage, int conn_id);

AtcT_Action_Handle
atc_task_action_close_create (AtcT_Action_Handle parent_action_handle, const char* src_tier_name, 
							  const char* dest_tier_name, AtcT_Action_Stage parent_action_stage, int conn_id);

AtcT_Action_Handle
atc_task_action_send_create (AtcT_Action_Handle parent_action_handle, const char* src_tier_name, 
							 const char* dest_tier_name, AtcT_Action_Stage parent_action_stage, int conn_id, int msg_size);

AtcT_Action_Handle
atc_task_action_send_create_noverify (AtcT_Action_Handle parent_action_handle, const char* src_tier_name, 
							 const char* dest_tier_name, AtcT_Action_Stage parent_action_stage, int conn_id, int msg_size,
								int appl_msg_number);

AtcT_Action_Handle
atc_task_action_wait_create (AtcT_Action_Handle parent_action_handle, const char* src_tier_name,
							 const char* dest_tier_name, AtcT_Action_Stage parent_action_stage,
							 double network_delay, double appl_delay, double user_delay);

AtcT_Action_Handle
atc_task_action_final_create (AtcT_Action_Handle parent_action_handle, const char* src_tier_name,
							  const char* dest_tier_name, AtcT_Action_Stage parent_action_stage);

AtcT_Action_Handle
atc_task_action_done_create (AtcT_Action_Handle parent_action_handle, const char* src_tier_name,
							 const char* dest_tier_name, AtcT_Action_Stage parent_action_stage);

AtcT_Action_Handle
atc_task_action_py_create (AtcT_Action_Handle parent_action_handle, const char* src_tier_name,
						   const char* dest_tier_name, AtcT_Action_Stage parent_action_stage,
						   char *py_func_name, void *py_obj_ptr);

AtcT_Action_Handle
atc_task_action_feedback_create (AtcT_Action_Handle parent_action_handle, const char* src_tier_name,
						   const char* dest_tier_name, AtcT_Action_Stage parent_action_stage,
						   char *py_func_name, void *py_obj_ptr, AtcT_Feedback_Type feedback_type, void *user_data);


/**	PURPOSE: Creates a new tier with the specified name.						**/
/**	REQUIRES: A valid task handle and new name for the tier.					**/
/**	EFFECTS: A new tier is added to the task. The tier desc structure is		**/
/**				updated with information about the new tier.					**/
/**	RETURN VALUE: Index of the newly added tier.								**/
int
atc_task_tier_add (AtcT_Task_Handle task_handle, const char* tier_name);

/**	PURPOSE: Looks up the current tier name (which may be different due to chaining)	**/
/**	REQUIRES: A valid action handle and a current tier name.					**/
/**	EFFECTS: Copies the new tier name into new_tier_name.  If the tier is not found or has **/
/**				not changed, orig_tier_name is copied into new_tier_name	**/
void
atc_task_tier_name_lookup (AtcT_Action_Handle action_handle, const char *orig_tier_name, char *new_tier_name);

/**	PURPOSE: Marks the task as completed.										**/
/**	REQUIRES: A valid task handle.												**/
/**	EFFECTS: Sets the task_done flag. If a child action of a defunct task is	**/
/**				is accessed, a handle to an abort action is returned.			**/
/**	RETURN VALUE: True if the function succeeded; false otherwise.				**/
VosT_Fun_Status
atc_task_quit (AtcT_Task_Handle task_handle);


short
atc_task_is_done (AtcT_Task_Handle task_handle);


/**	PURPOSE: Gets the default value of the attribute specified by attr_name.	**/
/**	REQUIRES: A valid task handle and attribute name.							**/
/**	EFFECTS: None																**/
/**	RETURN VALUE: Value of the specified attribute.								**/

AtcT_Compcode
atc_task_attr_int_get (AtcT_Task_Handle task_handle, const char *attr_name, int *attr_int);

AtcT_Compcode
atc_task_attr_double_get (AtcT_Task_Handle task_handle, const char *attr_name, double *attr_dbl);

AtcT_Compcode
atc_task_attr_string_get (AtcT_Task_Handle task_handle, const char *attr_name, char *attr_str);

AtcT_Compcode
atc_task_attr_type_get (AtcT_Task_Handle task_handle, const char *attr_name, AtcT_Attr_Type *attr_type);

AtcT_Compcode
atc_task_attr_desc_get (AtcT_Task_Handle task_handle, const char *attr_name, char *desc_str);

int
atc_task_attr_count_get (AtcT_Task_Handle task_handle);

VosT_Ll_Desc*
atc_task_attr_names_get (AtcT_Task_Handle task_handle);


/**	PURPOSE: Adds a task as a child to another task.							**/
/**	REQUIRES: A valid destination task handle, name of the app or ATC model		**/
/**		that will be added as the child, the index after which the task is to	**/
/**		be added and whether the task is blocking or not.						**/
/**	EFFECTS: The child task is read in and the actions from the child task are	**/
/**		assigned ids starting the highest action index in the task so far. A	**/
/**		child task ptr containing the child action handle and starting and		**/
/**		ending action indices is created and stored in the destination task		**/
/**		handle's list of child tasks. This enables searching based on index.	**/
/**	RETURN VALUE: VOSC_SUCCESS if task was successfully added; else VOSC_FAILURE**/
AtcT_Task_Handle
atc_task_child_task_add (AtcT_Task_Handle dest_task_handle, const char* model_name,
						 AtcT_Action_Handle parent_action_handle, 
						 AtcT_Action_Stage parent_action_stage, int blocking,
						 PrgT_String_Hash_Table *tier_mapping_htable,
						 AtcT_Action_Handle *final_resp_handle);


/**	PURPOSE: Gets the parent action handle of the specified action.				**/
/**	REQUIRES: A valid action handle.											**/
/**	EFFECTS: None.																**/
/**	RETURN VALUE: Parent action handle of the specified action.					**/
AtcT_Action_Handle
atc_task_action_parent_get (AtcT_Action_Handle action_handle);


/**	Keeps getting the parent until a message action is found.	**/
AtcT_Action_Handle
atc_task_action_parent_msg_get (AtcT_Action_Handle action_handle);


/**	PURPOSE: Gets the number of child action handles of type 'message.'			**/
/**	REQUIRES: A valid action handle.											**/
/**	EFFECTS: None.																**/
/**	RETURN VALUE: Number of child action handles of the specified action.		**/
int
atc_task_action_child_msg_count_get (AtcT_Action_Handle parent_action_handle, 
									 AtcT_Action_Stage parent_action_stage);


AtcT_Action_Handle
atc_task_action_child_msg_get (AtcT_Action_Handle parent_action_handle,
							   AtcT_Action_Stage parent_action_stage, int child_index);

/**	PURPOSE: Removes all the child events of the specified parent action.		**/
/**	REQUIRES: A valid action handle.											**/
/**	EFFECTS: The child actions of the specified action handle will not be		**/
/**		executed during a DES.													**/
/**	RETURN VALUE: VOSC_SUCCESS if events canceled; VOSC_FAILURE otherwise.		**/
VosT_Fun_Status
atc_task_child_actions_cancel (AtcT_Action_Handle parent_action_handle,
							   AtcT_Action_Stage action_stage);


double
atc_task_timeout_get (AtcT_Task_Handle task_handle);


VosT_Fun_Status
atc_task_action_msg_cancel (AtcT_Action_Handle action_handle);


int
atc_task_simple_discovery_used (AtcT_Task_Handle task_handle);


int
atc_task_tier_desc_sync (AtcT_Task_Handle dest_handle, AtcT_Task_Handle src_handle);


VosT_Fun_Status
atc_task_destroy (AtcT_Task_Handle task_handle);


/**	PURPOSE: Get the last action in the task. If the last action is the abort	**/
/**		as in most tasks, this function returns the action before that.			**/
/**	REQUIRES: A valid task handle.												**/
/**	EFFECTS: None																**/
/**	RETURN VALUE: The last non-abort action handle in the task.					**/
AtcT_Action_Handle
atc_task_last_action_get (AtcT_Task_Handle task_handle);


/**	REQUIRES: An action handle.													**/
/**		If the action handle is valid, it is set as the final response for the	**/
/**		task. This API checks to see if the action belongs to a child task		**/
/**		instance. If it is, it sets the final response index in the				**/
/**		corresponding child task handle.										**/
/**		If the action handle is invalid, the final response action for the		**/
/**		corresponding task is reset.											**/
/**	EFFECTS: Sets or resets the final response action in a task instance.		**/
/**	RETURNS: The status of the function.										**/
/*	SPR 63634	*/
VosT_Fun_Status
atc_task_final_response_set (AtcT_Action_Handle final_action_handle);


/*********************************************************************************/
/**									Action APIs									**/
/*********************************************************************************/

/**	PURPOSE: Gets the status of an action.										**/
/**	REQUIRES: A valid action handle.											**/
/**	EFFECTS: Gets the status of an action.										**/
/**	RETURN VALUE: The status of the specified action handle.					**/
AtcT_Msg_Status
atc_msg_status_get (AtcT_Action_Handle action_handle);


/**	PURPOSE: Sets the status of an action.										**/
/**	REQUIRES: A valid action handle.											**/
/**	EFFECTS: Sets the status of an action.										**/
/**	RETURN VALUE: VOSC_SUCCESS on successful completion; VOSC_FAILURE otherwise.**/
VosT_Fun_Status
atc_msg_status_set (AtcT_Action_Handle action_handle, AtcT_Msg_Status new_status);


VosT_Fun_Status
atc_action_msg_size_dist_get (AtcT_Action_Handle action_handle, int *msg_size,
							  AtcT_Dist_Type *dist_type, double *dist_val1, double *dist_val2);

VosT_Fun_Status
atc_action_msg_size_set (AtcT_Action_Handle action_handle, int new_msg_size);


VosT_Fun_Status
atc_action_conn_index_set (AtcT_Action_Handle action_handle, int new_conn_idx);

VosT_Fun_Status
atc_action_conn_index_override (AtcT_Action_Handle action_handle);

VosT_Fun_Status
atc_action_network_delay_dist_get (AtcT_Action_Handle action_handle, double *network_delay,
								   AtcT_Dist_Type *dist_type, double *dist_val1, double *dist_val2);

VosT_Fun_Status
atc_action_appl_delay_dist_get (AtcT_Action_Handle action_handle, double *appl_delay,
								AtcT_Dist_Type *dist_type, double *dist_val1, double *dist_val2);

VosT_Fun_Status
atc_action_appl_delay_set (AtcT_Action_Handle action_handle, double new_delay);


double
atc_action_user_delay_get (AtcT_Action_Handle action);

VosT_Fun_Status
atc_action_user_delay_dist_get (AtcT_Action_Handle action_handle, double *user_delay,
								AtcT_Dist_Type *dist_type, double *dist_val1, double *dist_val2);

VosT_Fun_Status
atc_action_user_delay_set (AtcT_Action_Handle action_handle, double new_delay);


int
atc_action_original_index_get (AtcT_Action_Handle action_handle);


AtcT_Action_Handle
atc_action_from_name_get (AtcT_Task_Handle parent_task_handle, AtcT_Task_Handle child_task_handle,
						  const char* action_name);


const char*
atc_action_name_get (AtcT_Action_Handle action_handle);


VosT_Fun_Status
atc_action_dependent_set (int action_index, AtcT_Action_Handle parent_handle,
						  AtcT_Action_Stage parent_action_stage);

VosT_Fun_Status
atc_action_dependent_remove (int action_index, AtcT_Action_Handle parent_handle,
						  AtcT_Action_Stage parent_action_stage);

int
atc_connection_from_name_get (AtcT_Task_Handle task_handle, const char* tag);


const char*
atc_connection_tag_get (AtcT_Task_Handle task_handle, int connection);


/**	PURPOSE: Adds the specified action index as a start or end dependency to	**/
/**				the specified parent action.									**/
/**	REQUIRES: A valid parent action handle.										**/
/**	EFFECTS: Makes a copy of the parent action object, sets the dependency		**/
/**				information on the newly created action object, and adds it to	**/
/**				the override action dictionary.	Reallocates the memory for the	**/
/**				the dependency array.											**/
/**	RETURN VALUE: True if the function succeeded; false otherwise.				**/
VosT_Fun_Status
atc_action_dependent_add (int action_index, AtcT_Action_Handle parent_handle,
						  AtcT_Action_Stage parent_action_stage);


AtcT_Action_Stage
atc_action_dependency_stage_get (AtcT_Action_Handle action_handle);


/*	psukumar: 12/16/05	*/
/*	APIs to be used by the ACE Brain when an action is a SOAP message.	*/

/** PURPOSE: Determines whether this message belongs to a WSDL operation. **/
/** REQUIRES: A valid action handle. **/
/** RETURNS: VOSC_TRUE if the message is from a WSDL op; VOSC_FALSE otherwise. **/
/** EFFECTS: None. **/
VosT_Boolean
atc_action_is_soap_message (AtcT_Action_Handle action_handle);


/** PURPOSE:  Determines whether a bulk size has been specified for the WSDL message. **/
/** REQUIRES: A valid action handle. The message must be a WSDL message. **/
/** RETURNS:  VOSC_TRUE if a bulk size has been specified; VOSC_FALSE otherwise. **/
/** EFFECTS: None. **/
VosT_Boolean
atc_action_bulk_size_specified (AtcT_Action_Handle action_handle);


/** PURPOSE: Obtains the bulk size of the WSDL message. If a distribution is specified,	**/
/**				the dist_type and two dist_val arguments are filled in. If a constant	**/
/**				value is specified, the arg_size value is filled in.					**/
/** REQUIRES: A valid action handle. The message must be a WSDL message. **/
/** RETURNS:  VOSC_SUCCESS if the bulk size is determined successfully; VOSC_FAILURE if	**/
/**				the message is not WSDL or a bulk size is not specified.				**/
/** EFFECTS: None. **/
VosT_Fun_Status
atc_action_bulk_size_dist_get (AtcT_Action_Handle action_handle, AtcT_Dist_Type *dist_type, 
							   int *dist_val1, int *dist_val2, int *arg_size);


/** PURPOSE: Determines the number of arguments in the WSDL message. **/
/** REQUIRES: A valid action handle. The message must be a WSDL message. **/
/** RETURNS: The number of top-level arguments in the WSDL message. **/
/** EFFECTS: None. **/
int
atc_action_arg_count_get (AtcT_Action_Handle action_handle);


/** PURPOSE: Function to get a handle on the argument at the specified index. **/
/** REQUIRES: A valid action handle. The message must be a WSDL message and the index **/
/**				must be a valid index for the argument list. **/
/** RETURNS: A valid arg handle if the above criteria are met; an invalid handle otherwise. **/
/** EFFECTS: None. **/
AtcT_Arg_Handle
atc_action_arg_handle_get (AtcT_Action_Handle action_handle, int arg_index);


/** PURPOSE: Determines whether an argument is a complex argument or not. **/
/** REQUIRES: A valid argument handle. **/
/** RETURNS: VOSC_TRUE if the argument is complex; VOSC_FALSE otherwise. **/
/** EFFECTS: None. **/
VosT_Boolean
atc_action_arg_is_complex (AtcT_Arg_Handle arg_handle);


/** PURPOSE: Determines whether a bulk size has been specified for a complex argument. **/
/** REQUIRES: A valid argument handle. The argument being queries must be complex. **/
/** RETURNS: VOSC_TRUE is the argument is complex and bulk size has been specified. **/
/** EFFECTS: None. **/
VosT_Boolean
atc_arg_bulk_size_specified (AtcT_Arg_Handle arg_handle);


/** PURPOSE: Determines the number of sub-arguments in a complex argument. **/
/** REQUIRES: A valid argument handle. The argument being queried must be complex. **/
/** RETURNS: The number of sub-arguments in the complex parent argument. **/
/** EFFECTS: None. **/
int
atc_arg_arg_count_get (AtcT_Arg_Handle parent_arg_handle);


/** PURPOSE: Gets a handle on the sub-argument at the specified index for a complex argument. **/
/** REQUIRES: A valid argument. The argument being queried must be complex. The index must **/
/**				be a valid index into the list of sub-arguments. **/
/** RETURNS: A valid sub-argument handle at the specified index if the above criteria are met. **/
/** EFFECTS: None. **/
AtcT_Arg_Handle
atc_arg_arg_handle_get (AtcT_Arg_Handle parent_arg_handle, int arg_index);


/** PURPOSE: Determines the size of the argument. **/
/** REQUIRES: A valid argument handle. If this is a complex argument, a bulk size **/
/**				must have been specified. This function does not compute the size **/
/**				recursively. **/
/** RETURNS: The size of the argument, either as a distribution or a constant value. **/
/** EFFECTS: None. **/
VosT_Fun_Status
atc_arg_size_dist_get (AtcT_Arg_Handle arg_handle, AtcT_Dist_Type *dist_type, 
					   int *dist_val1, int *dist_val2, int *arg_size);


/** PURPOSE: Determines whether the argument is valid. **/
/** REQUIRES: An argument handle. **/
/** RETURNS: AtcC_Compcode_Success if the argument is valid; AtcC_Compcode_Failure otherwise. **/
/** EFFECTS: None. **/
AtcT_Compcode
atc_arg_valid (AtcT_Arg_Handle arg_handle);


/*********************************************************************************/
/**									Python APIs									**/
/*********************************************************************************/

/**	PURPOSE: Sets the Python object corresponding to a task instance in the		**/
/**		task ptr. This allows for invocation of the functions on the proper		**/
/**		Python object.															**/
/**	REQUIRES: A valid task handle and Python object.							**/
/**	EFFECTS: None																**/
/**	RETURN VALUE: True on success; false on failure.							**/
VosT_Fun_Status
atc_task_py_object_set (AtcT_Task_Handle task_handle, void* py_obj_ptr);

/**	PURPOSE: Gets the Python object corresponding to a task instance from the	**/
/**		task ptr.																**/
/**	REQUIRES: A valid task handle.												**/
/**	EFFECTS: None																**/
/**	RETURN VALUE: The Python object corresponding to this task instance.		**/
void*
atc_task_py_object_get (AtcT_Task_Handle task_handle);

void*
atc_task_py_object_from_action_get (AtcT_Action_Handle action_handle);

/**	PURPOSE: Gets the name of the temporary file used to store the Python code.	**/
/**	REQUIRES: A valid task handle.												**/
/**	EFFECTS: None																**/
/**	RETURN VALUE: Name of the temporary file.									**/
const char*
atc_task_py_filename_get (AtcT_Task_Handle task_handle);

char*
atc_task_py_classname_get (AtcT_Task_Handle task_handle);

char*
atc_action_py_func_name_get (AtcT_Action_Handle action_handle);

void *
atc_action_py_user_data_get (AtcT_Action_Handle action_handle);

AtcT_Feedback_Type
atc_action_py_feedback_type_get (AtcT_Action_Handle action_handle);

int
atc_task_py_exists (AtcT_Task_Handle task_handle);


PrgT_List *
atc_task_tiers_get_including_children (AtcT_Task_Handle task_handle);

PrgT_List *
atc_task_child_tiers_get (AtcT_Task_Handle task_handle);

PrgT_List *
atc_task_tier_source_task_get (AtcT_Task_Handle task_handle, const char *tier_name);

void
atc_action_original_children_restore (AtcT_Action_Handle action);

/*********************************************************************************/
/**									Other APIs									**/
/*********************************************************************************/

const char*
Atc_Temp_Dir_Path_Access (void);

AtcT_Task_Handle
atc_task_handle_invalid_get (void);

AtcT_Action_Handle
atc_action_handle_invalid_get (void);

AtcT_Action_Handle
atc_action_handle_invalid_in_current_task_get (AtcT_Task_Handle task_handle);

int
atc_task_deployment_status_get (AtcT_Task_Handle task_handle, const char* tiername);

const char*
atc_task_name_get (AtcT_Task_Handle task_handle);

double
atc_dist_mean_compute (AtcT_Dist_Type dist_type, double arg1_value, double arg2_value);

VosT_Boolean
atc_task_has_valid_actions (AtcT_Task_Handle task_handle);

AtcT_Action_Handle
atc_action_handle_dummy_get (AtcT_Task_Handle task_handle);

void
Atc_Use_Cached_Task_Always (int use_cached_task);

AtcT_Atf_Daisy_Chain*
atc_atf_msg_daisy_chain_create (AtcT_Task_Handle task_hndl);

PrgT_Compcode
atc_atf_msg_daisy_chain_free (AtcT_Atf_Daisy_Chain* daisy_chain_ptr);

AtcT_Atf_Daisy_Chains_Per_Conn*
atc_atf_convert_daisy_chain_to_per_connection (AtcT_Atf_Daisy_Chain* daisy_chain_ptr);

PrgT_Compcode
atc_atf_daisy_chains_per_conn_free (AtcT_Atf_Daisy_Chains_Per_Conn* daisy_chains_per_conn_ptr);

int
atc_atf_num_acks_estimate (int num_tcp_pkts, AtcT_Atf_Message* msg_ptr, PrgT_Boolean* previous_msg_acked_ptr, int msg_src_tier_id, OsysT_Random_Stream_Handle* random_stream_ptr, OsysT_Random_Distribution_Handle* uniform_dist_handle_ptr);


EXTERN_C_END

#endif  /* #ifndef HEADER_FILE_atc_h */
