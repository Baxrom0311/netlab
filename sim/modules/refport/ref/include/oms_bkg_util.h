/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_bkg_util.h (4551 bytes, 104 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_simple_cpu.pr.c and the oms_bgutil cycle.
 */
/* Opnet Model Support package			*/
/* Background Utilization sub-package	*/

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_OMS_BKG_UTIL_H_INCLUDED_
#define _OMS_BKG_UTIL_H_INCLUDED_

/* Symbol for export	*/
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

#include "oms_bgutil.h"
#include "oms_dist_support.h"

#if defined (__cplusplus)
extern "C" {
#endif

/*	------------ (SECTION_DS) Data Structures ------------	*/

/*	Data structure for storing background utilization		*/
/*	specification like time and background utilization.		*/
typedef struct
	{
	double	time;				/*	Specified Simulation time in sec.				*/
	double	bkg_util;			/*	Background utilization for given time period.	*/
	} OmsT_Bkg_Util_Record;

/*	Data structure for background utilization information.	*/
typedef struct
	{
	OmsT_Bkg_Util_Record*		bkg_util_table;		/*	background utilization specification table.	*/
	int							current_index;		/*	current index in the background utilization */
													/*	table.										*/
	int							max_index;			/*	maximum index of the background utilization */
													/*	table.										*/
	} OmsT_Bkg_Util_Info;

/*	Data structure for queue wait handle, processing time 	*/
/*	accumulator and the packet counter.						*/
typedef struct
	{
	Qwhandle			qwait_handle;		/*	queue wait handle used in qwait KP.						*/
	double				proc_time_accum;	/*	accumulated delay for the packet that is used for 		*/
	                                        /*	computing average processing time.						*/
	double				pk_count;			/*	total count of the packets.								*/
	OmsT_Dist_Handle	intarrival_dist_ptr;/* Last used distribution for bgutil packet interarrivals.	*/
	double				mean_arrival_rate;	/* Last observed bgutil packet arrival rate.				*/
	} OmsT_Bkg_Util_Queue_Info;

/* State to pass into the job estimation callback procedures of op_dist_qwait_est (). */
typedef struct
	{
	OsmT_Bgutil_Objtype bgutil_objtype;	/* Indicates the type of the work state for		*/
	                                    /* for proper casting in the callback functions.*/ 
	double 		est_job_work_mean; 		/* Mean explicitly modeled job size (in secs). 	*/
	double		est_job_work_stddev;	/* Standard deviation of the above job size.	*/
	double 		utilization;			/* Current background utilization.				*/
	double		work_overhead;			/* Extra anount of work reqiured for processing	*/
	double		processing_rate;		/* Speed of server in bits/sec.					*/
	Boolean		use_mm1;				/* Indicates whether fixed processing (M/D/1)	*/
										/* or exponentially distributed (M/M/1)			*/
										/* processing is used for job complteion time	*/
										/* computation.									*/
	double		last_seen_ia_time; 		/* Previous mean interarrival time.				*/ 
	OmsT_Dist_Handle last_used_ia_dist_ptr; /* Handle to the PDF for ia time generation.*/
	} OmsT_Bkg_Util_Work_Proc_State;

/*	-----------	(SECTION_FUNC) Functions ------------------	*/
OMSC_EXPORT OmsT_Bkg_Util_Info*	oms_bkg_util_info_get (Objid bkg_util_comp_attr_objid);
OMSC_EXPORT double 				oms_bkg_util_delay_compute (double pkt_insertion_time, 
									OmsT_Bkg_Util_Queue_Info* queue_info_ptr,
									OmsT_Bkg_Util_Info* bkg_util_info_ptr, double proc_time, 
									double datarate, Packet* pkptr, 
									OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
									double cont_del_mean, double cont_del_stddev, double avg_overhead);
OMSC_EXPORT double				oms_bkg_util_return_constant (void *state, double start_time);
OMSC_EXPORT double				oms_bkg_util_return_lognormal (void *state, double start_time);
OMSC_EXPORT double				oms_bkg_util_return_exponential (void *state, double start_time);
OMSC_EXPORT double				oms_bkg_util_long_interval_return_work_in_q (void *state, 
									double start_time, double end_time, double work_in_q);
OMSC_EXPORT void				oms_bkg_util_table_print (int num_entries, 
									OmsT_Bkg_Util_Record* bkg_info_ptr);
OMSC_EXPORT double				oms_bkg_util_current_util_get (double current_time, 
									OmsT_Bkg_Util_Info* bkg_util_info_ptr,
									OmsT_Bkg_Util_Queue_Info* queue_info_ptr);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OMS_BKG_UTIL_H_INCLUDED_ */
