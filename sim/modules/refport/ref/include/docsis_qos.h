/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/docsis_qos.h (7246 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of docsis/docsis_attribute_definer.pr.c.
 */
/* docsis_qos_support.h								*/
/* Definitions of data structures for 	*/
/* DOCSIS model.						*/


/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_DOCSIS_QOS_H_INCLUDED_
#define _DOCSIS_QOS_H_INCLUDED_

/* Include directives.			*/
#include "opnet.h"
#include <stdio.h>
#include <stdarg.h>
#include <docsis.h>

#if defined (__cplusplus)
extern "C" {
#endif
	
/** Contention support.	**/
typedef enum
	{
	DocsisC_QoS_Req_Only = 1,
	DocsisC_QoS_Data_Only,
	DocsisC_QoS_Req_and_Data,
	DocsisC_QoS_None
	} DocsisT_QoS_Cont;
/* QoS Parameters passed in REQ message.	*/

/* Specifies who is responsible for channel ID assignment.	*/
typedef enum
	{
	DocsisC_Ch_Assgn_By_CMTS,
	DocsisC_Ch_Assgn_By_CM
	} DocsisT_Ch_Assgn_Mode;

typedef struct
	{
	Boolean				concat_support;
	Boolean				piggyback_sup;
    int 				SID;						/* SID						*/
    int 				address;					/* Address of CM.			*/
	int 				max_pkt_size;
    int 				priority;
	int					channel_id;					/* Upstream channel ID.		*/
	Objid 				cmts_objid;					/* Object ID of the CMTS	*/
	Objid				cm_objid;					/* Object ID of the CM node.*/
    DocsisT_QoS_Srvc	req_service;
	DocsisT_QoS_Cont	contention;
    DocsisT_QoS_Frag 	frag_mode;
	char*				upstr_phs_profile_name;		/* Upstream PHS size		*/
	char*				dwnstr_phs_profile_name;	/* Downstream PHS size		*/
	double 				prop_delay;					/* Propagation delay.		*/
	double              map_delay;                  /* MAP downstream delay.    */
	double              grant_interval;         	/* Grant interval for UGS.  */
	} DocsisT_QoS_Params;

	
typedef struct
	{
	int 					us_grant_slots;		/* Number of slots.		*/
    DocsisT_QoS_Params* 	qos_params;			/* QOS parameters.		*/
    double					us_grant_size;		/* Grant size in bits.	*/
	} DocsisT_Cmts_QoS_Entry;
	
typedef  struct
	{
    int 		req_type; 		
	int 		req_size; 		/* size of request in minislots or cells */
	int 		req_SID;  		/* SID of requester */
	double 		req_arrive_time;/* arrive time of a requst */
	} DocsisT_Request;

	
typedef struct 
	{
    int 		max_index;					/* Number of priorities.			*/
    int 		num_sys_slots;				/* Number of slots allocated for system maintenance.	*/
    int 		num_ies;					/* Number IEs.		*/
	int			num_requests;
	int			num_request_ies;			/* Number of request IEs.	*/
	int			num_pending_ies;
    int 		num_grant_ies;
	int			num_data_ack_ies;
	int			num_slots;					/* Number of slots in the MAP.	*/
    int 		last_index;
    int 		first_time;
    int 		max_ies;
    int 		max_slots;
	int*		list_size;
    int*		list_index;
    int*		horizon_length;
	List**		list_ptr;
	double 		map_start_time;
	double		map_time;					/* Time covered by the creating MAP	*/
	double		last_ack;
	double 		grant_time_in_map;
    double 		contention_time_in_map;		/* total contention time in the creating MAP	*/
    double 		max_time;
    double 		max_total_time;
	double		total_time;					/* Time covered by the creating MAP	*/
	} DocsisT_Lev_Data;
	
	
typedef struct
	{
    int 		init_region;
	Boolean		first_time;			/* Specifies whether this is the first 	*/
	                                /* time a MAP is created.				*/
    double 		coverage;			/* The number of bytes to be allocated 	*/
	                                /* station maintenance since the last 	*/
	                                /* MAP creation time.					*/
	double		stn_period;			/* Number of slots allocated for station*/
	                                /* maintenance per 1 station per 1 second*/
	double		last_click;			/* The last time a MAP was created.		*/
	double		init_region_timer;	/* Timer for init maintenance. Slots	*/
	                                /*  are allocated anytime this timer <=0.*/
	} DocsisT_Map_Sys_Ovrhd;

	
typedef struct
	{
	int 			attached_sid;	/* attached SID.						*/
	int 			return_region;	/* Specifies whether a grant is 		*/
	                                /* needed in the current MAP.			*/
	double 			poll_interval;	/* Period between actual data grants.	*/
	} DocsisT_Usg_Proc_Param;


typedef struct
	{
	int 			attached_sid;	/* Attached SID.					*/
    int 			return_region;	/* Specifies whether a grant is 	*/
	                                /* needed in the current MAP.		*/
    double 			poll_interval;	/* How often a station should be 	*/
	                                /* polled (seconds)					*/
    double 			sync_interval;	/* How often a station should be 	*/
	                                /* polled when the digital PLL is 	*/
	                                /* trying to sync to the source.	*/
    double 			drift_interval; /* How long a station is allowed to */
	                                /* lose sync with the station until	*/
	                                /* it is declared free-running again*/
    double 			max_poll_interval;/* How long until a station must 	*/
	                                  /* be polled.						*/
	} DocsisT_Rtp_Proc_Param;

/* Type of the call (invocation) to RTP process model.	*/
typedef enum
	{
	DocsisC_Rtp_Type_Req = 1,
	DocsisC_Rtp_Type_Click,
	DocsisC_Rtp_Type_Grant
	} DocsisT_Rtp_Type;

/* Type of the call (invocation) to USG process model.	*/	
typedef enum
	{
	DocsisC_Usg_Type_Click = 2,
	DocsisC_Usg_Type_Grant
	} DocsisT_Usg_Type;

typedef struct 
	{
    int 		priority;
	int 		size;
	int 		sid;
	} DocsisT_QoS_Usg_Service;	

/* Function definition - they are used by CMTS to call the right child process.	*/
typedef int (f_int)(void*);
typedef void (f_void)(void*);

	
typedef struct 
	{
    int 				grant_required;
	int					grant_pending;
    int 				state;
    int 				modulus;
	int*				return_region;
    f_int* 				click_req;			/* click request function. It invokes 	*/
	                                        /* the process which will determine 	*/
	                                        /* whether a grant should be given	*/
    f_void*	 			reset_req;			/* function used after a grant has been	*/
	                                        /* received, it is used to inform the	*/
	                                        /* child process that a grant has been 	*/
	                                        /* given.								*/
    f_void*				request_ind;		/* Function used to initialize a child	*/
	                                        /* process that gives grants.			*/
	double 				last_grant;
    Prohandle 			opt_subprocess;
	} DocsisT_Svc_Envelope;


typedef struct
	{
	DocsisT_QoS_Srvc		service_type;
    int						SID;
    int						list_index;
    int						cm_priority;
    int						frag_capability;
	const char*				upstr_phs_profile_name;		/* Upstream PHS name	*/
	const char*				dwnstr_phs_profile_name;	/* Downstream PHS name	*/
    DocsisT_Svc_Envelope*	shaping;
	} DocsisT_QoS_Master_Entry;
	

typedef struct
	{
    int						SID;
    int						ch_id;
	} DocsisT_Sid_Ch_Entry;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif
	
/* End if for protection against multiple includes. */
#endif /* _DOCSIS_QOS_H_INCLUDED_ */
