/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_failrec_support.h (3904 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_failrec_support.h				*/
/* OPNET Model Support package			*/
/* Failure-Recovery Conf. sub-package   */

/****************************************/
/* 	   Copyright (c) 1987-2008        	*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_FAILREC_SUPPORT_H_INCL_
#define _OMS_FAILREC_SUPPORT_H_INCL_


#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/***** Constants ***********/
#define OMSC_FAILREC_FILE_LINE_COUNT		3

/***** Macro Definitions ***/

/* Enumeration constants to define the type of object to be	*/
/* failed or recovered.										*/
typedef enum OmsT_FailRec_Objtype 
	{
	OmsC_Failrec_Objtype_Node = 0,
	OmsC_Failrec_Objtype_Link = 1
	} OmsT_Failrec_Objtype;

/* Enumerated constants to define the Node Failure Mode.	*/
typedef enum OmsT_Node_Failure_Mode
	{
	OmsC_Failrec_Failure_Mode_Node_Only = 0,
	OmsC_Failrec_Failure_Mode_Node_And_Attached_Links = 1,
	OmsC_Failrec_Failure_Mode_Attached_Links_Only = 2
	} OmsT_Node_Failure_Mode;	
		
/***** Data Structures *****/

/* Data structure to store information every failure and receovery		*/
/* specification. A table of these data structures will be maintained	*/
/* by each "controller" entity in the network.							*/
typedef struct
	{
	double				time;					/* Time at which the specified object	*/
												/* (node ot link) will change status.	*/
	int					action;					/* Action to be performed at the given	*/
												/* object at the specified time. It can	*/
												/* be to fail or recover the object.	*/
	Objid				target_objid;			/* Object identifier (of node or link)	*/
												/* whose status will change.			*/
	int					object_type;			/* Type of object (link or node) for	*/
												/* which this record exists.			*/
	} OmsT_Failrec_Record;


/* Table of all the changes that the "controller" node needs to perform	*/
/* The final form of this table contains time-ordered specification.	*/
typedef struct
	{
	int				    node_failure_mode;		/* Mode in which to fail nodes          */ 
												
	List*				failrec_list_ptr;		/* Time-ordered list of specification	*/
												/* record indicating the time, object	*/
												/* and action to be performed.			*/
	int					current_size;			/* Current size of the above list. Used	*/
												/* to track pending action items.		*/
	Evhandle			next_action_evh;		/* Event handle for the next action		*/
												/* scheduled (always for the first		*/
												/* entry in the "failrec_list".			*/
	double				next_action_time;		/* Time at which the next action is		*/
												/* scheduled.							*/
	Anvid				failrec_anvid;			/* Numeric identifier to reference a	*/
												/* viewer. All animation updates will	*/
												/* be performed in thsi viewer.			*/
	} OmsT_Failrec_Info;


/* Data structure to store the link object ID and flags indicating whether 	*/
/* the link itself failed, or a connected node failed. 						*/
typedef struct
	{
	Objid				link_objid;				/* Object ID of the link.				*/
	int					link_failed;			/* A link could fail because the link	*/
	int					node_failed;			/* was explicitly failed, or because a	*/
												/* node to which it is connected failed.*/
												/* These flags indicate which of these 	*/
												/* conditions caused the link to fail.	*/
	} OmsT_Link_Fail_Info;

	

/***** Procedures *****/

OMSC_EXPORT void
oms_failrec_info_record_init (int object_type, Objid parent_subnet_objid, Objid failrec_attr_objid);

OMSC_EXPORT void
oms_failrec_info_record_init_from_file (int object_metatype, Objid parent_subnet_objid, char * filename);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif

