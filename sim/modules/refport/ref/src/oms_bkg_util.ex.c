/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_bkg_util.ex.c (18698 bytes, 534 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the link closure of llm/llm_mac.pr.c (sim/modules/refport/CMakeLists.txt, "llm/llm_mac.pr.c's link closure").
 */
/* Opnet Model Support package			*/
/* Background Utilization sub-package	*/

/****************************************/
/*      Copyright (c) 1986-2008		*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/* Define a symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- 				*/
#include "opnet.h"
#include "oms_bkg_util.h"
#include "oms_bgutil.h"
#include "oms_dist_support.h"
#include "oms_data_def.h"

/*  ----------- (SECTION_FUNC) Functions ------------------ */

OMSC_EXPORT OmsT_Bkg_Util_Info*
oms_bkg_util_info_get (Objid bkg_util_comp_attr_objid)
	{
	int						i;
	int						index = 0;
	int						bkg_util_attr_entries = 0;
	double					time = 0.0;
	double					bkg_utilization = 0.0;
	OmsT_Bkg_Util_Info*		bkg_util_info;
	Objid					bkg_util_entry_objid;
	Compcode				status;
	char					msg [512];
	static Boolean				already_called = OPC_FALSE;
	static double				traffic_growth_factor;
	
	/**	This function gets the background utilization 		**/
	/**	information that includes utilization table, current**/
	/**	and maximum index of the table.						**/
	FIN (oms_bkg_util_info_get (bkg_util_comp_attr_objid));

	if (already_called == OPC_FALSE)
		{
		/* This is the first call. We only need to do this once. */
		already_called = OPC_TRUE;
		
		/* Get the value for the simulation attribute traffic growth factor. */
		if (op_ima_sim_attr_exists ("Traffic Scaling Factor") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_DOUBLE, "Traffic Scaling Factor", &traffic_growth_factor);
			}
		else
			{
			/* If the simulation attribute is not set, set it to 1.0				   */
			traffic_growth_factor = 1.0;
			}
		}
	
	/*	Allocate memory for the background utilization 		*/
	/*	information.										*/
	bkg_util_info = (OmsT_Bkg_Util_Info *) op_prg_mem_alloc (sizeof(OmsT_Bkg_Util_Info));

	/*	Inialize the counter for table index.				*/
	bkg_util_info->current_index = 0;
	
	/*	Obtain number of entries for the compound attribute.	*/
	bkg_util_attr_entries = op_topo_child_count (bkg_util_comp_attr_objid, OPC_OBJTYPE_GENERIC);
	
	/*	Allocate memory for the background utilization		*/
	/*	table based on the number of entries.				*/
	bkg_util_info->bkg_util_table = (OmsT_Bkg_Util_Record *) op_prg_mem_alloc (bkg_util_attr_entries * sizeof (OmsT_Bkg_Util_Record));

	/*	Loop through the total number of entries to obtain 	*/
	/*	time and utilization.								*/
	for (i = 0; i < bkg_util_attr_entries; i++)
		{
		/*	Obtain the objid for each entry in the background*/
		/*	utilization table based on the number of entries.*/
		bkg_util_entry_objid = op_topo_child (bkg_util_comp_attr_objid, OPC_OBJTYPE_GENERIC, i);

		/*	Obtain value for the attributes for each entry.	*/
		status = op_ima_obj_attr_get (bkg_util_entry_objid, "time", &time);

		if (status == OPC_COMPCODE_FAILURE)
			{
			op_sim_end ("Unable to get attribute \"time\" from compound attribute",
						"\"background Utilization\"", OPC_NIL, OPC_NIL);
			}
			
		 status = op_ima_obj_attr_get (bkg_util_entry_objid, "background utilization", &bkg_utilization);

		 if (status == OPC_COMPCODE_FAILURE)
			 { 
			 op_sim_end ("Unable to get attribute \"background utilization\" from compound attribute", 
						 "\"background Utilization\"", OPC_NIL, OPC_NIL);
			 }

		/*	Ignore the entry if specified time is less then */
		/*	the time for the previous entry and issue a 	*/
		/*	warning.										*/
		if ((index > 0) && (bkg_util_info->bkg_util_table [index-1].time > time))
			{
			sprintf (msg, "time (%f) is less then the time (%f) for the  previous entry.", time, bkg_util_info->bkg_util_table [index-1].time);
			op_sim_message ("Ignoring the background utilization entry as specified",  msg);
			}
		else
			{
			/*	Assign the values in the table.					*/
			bkg_util_info->bkg_util_table [index].time     = time;

			/* Multiply by the traffic growth factor. */
			bkg_util_info->bkg_util_table [index].bkg_util = (bkg_utilization/100) * traffic_growth_factor;
			index++;
			}
		}


	/*	Set max index of the background utilization table.	*/
	bkg_util_info->max_index = index - 1;

	FRET (bkg_util_info);
	}

OMSC_EXPORT double
oms_bkg_util_delay_compute (double pkt_insertion_time, OmsT_Bkg_Util_Queue_Info* queue_info_ptr,
	OmsT_Bkg_Util_Info* bkg_util_info_ptr, double proc_time, double datarate,
	Packet* pkptr, OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr, double cont_del_mean,
	double cont_del_stddev, double avg_overhead)
	{
	double							current_time = 0.0;
	double							static_bkg_util;
	double							routed_bkg_util;
	double							current_bkg_util = 0.0;
	double							mean_job_size = 0.0;
	double							bg_delay = 0.0;
	double							bg_mean_arrival_rate = 0.0;
	double							routed_packets_per_sec;
	double							routed_pk_size_std_dev;
	OmsT_Bkg_Util_Work_Proc_State	work_proc_state;
	
	/**	This function computes background delay based on the **/
	/**	parameters passed in.								 **/
	FIN (oms_bkg_util_delay_compute (pkt_insertion_time, queue_info_ptr, bkg_util_info_ptr, 
		proc_time, datarate, pkptr, bgutil_routed_state_ptr, cont_del_mean, cont_del_stddev));

	/*	Obtain current simulation time.						*/
	current_time = op_sim_time ();

	/*	Determine the current background utilization from 	*/
	/*	the background utilization table.					*/
	static_bkg_util = oms_bkg_util_current_util_get (current_time, bkg_util_info_ptr, queue_info_ptr);

	if (bgutil_routed_state_ptr == OPC_NIL)
		{
		/* We do not have any routed background utilization in this sim. */
		routed_bkg_util = 0;
		routed_packets_per_sec = 0;
		}
	else
		{
		/* Determine the current routed background traffic util. */
		/* This packet might contain a background utilization tracer packet.			*/
		/* Obtain the background utilization till the current time.						*/
		/* The value returned denotes the background utilization which is valid until 	*/
		/* right before the current time.  												*/
		routed_bkg_util = oms_bgutil_routed_utilization_get (bgutil_routed_state_ptr, 
			pkptr, current_time, datarate, &routed_packets_per_sec, 
			&routed_pk_size_std_dev, OmsC_Bgutil_Get_Prev);
		}

	/* Add together the statically specified util w/ the routed utilizatoin. */
	current_bkg_util = routed_bkg_util + static_bkg_util;

	/* Cap the offered background utilizatoin load. */
	if (current_bkg_util > 1.0)
		{
		current_bkg_util = 1.0;
		}
	
	/*	Calculate the mean job size which is running 	*/
	/*	average of job service times (delay). We will	*/
	/*	use mean job size as the size of the background	*/
	/*	delay packets.									*/
	queue_info_ptr->proc_time_accum += proc_time;
	queue_info_ptr->pk_count++;

	if (routed_packets_per_sec == 0 ||
		routed_bkg_util == 0)
		{
		/* No routed background traffic, so use the mean size. */
		mean_job_size = queue_info_ptr->proc_time_accum/queue_info_ptr->pk_count;

		/*	Minimum job size is a single bit packet. This is*/
		/*	to avoid 0 for mean background packet 			*/
		/*	interarrival times.								*/
		if (mean_job_size == 0.0)
			{
			mean_job_size = 1.0 / datarate;
			}
		}
	else
		{
		/* Calc the mean job size from the routed traffic spec. */
		mean_job_size = routed_bkg_util / routed_packets_per_sec;
		}
		
	/*	Check if current utilization is zero.			*/
	if (current_bkg_util == 0.0)
		{
		/*	Background delay is zero.					*/
		bg_delay = 0.0;

		/* Indicate in the qwait handle that any future */
		/* background utilization should not start		*/
		/* before now.									*/
		queue_info_ptr->qwait_handle.est_start_time = current_time;
		}
	else
		{
		if (current_bkg_util < 0.01) 
			{
			bg_mean_arrival_rate = 0.0;
			}
		else
			{
			/*	Calculate the mean background packet 		*/
			/*	interarrival rate.							*/
			bg_mean_arrival_rate = current_bkg_util/mean_job_size;
			}

		/* Set the state which will be used in the job 		*/
		/* estimation callbacks.							*/
		work_proc_state.utilization = current_bkg_util;

		/* Indicate that the type of the bgutil state is a	*/
		/* LAN model.										*/
		work_proc_state.bgutil_objtype = OmsC_Bgutil_Objtype_Lan;
		
		/* Store the processing rate to determine the		*/
		/* minimum service time based on the minimum packet	*/
		/* size when necessary.								*/
		work_proc_state.processing_rate = datarate;

		/* Store the previous parameters that are used to	*/
		/* compute the interarrival times.					*/
		work_proc_state.last_seen_ia_time      = 1.0/ queue_info_ptr->mean_arrival_rate;
		work_proc_state.last_used_ia_dist_ptr  = queue_info_ptr->intarrival_dist_ptr;
		
		/* If this is a shared LAN, then we must use the	*/
		/* supplied arguments for contention delay modeling	*/
		/* of the "superficial" bgutil packets.				*/
		if (cont_del_mean != -1.0)
			{
			work_proc_state.est_job_work_mean = cont_del_mean;
			work_proc_state.est_job_work_stddev = cont_del_stddev;
			work_proc_state.work_overhead = avg_overhead;
			work_proc_state.use_mm1 = OPC_TRUE;
			}
		else
			{
			/* 	This represents the swicthed mode of operation of	*/
			/*	the LANs. We will use fixed service delays (as the	*/
			/*	switching rate is constant.)						*/
			work_proc_state.est_job_work_mean = mean_job_size;
			work_proc_state.est_job_work_stddev = 0.0;
			work_proc_state.work_overhead = 0.0;
			work_proc_state.use_mm1 = OPC_FALSE;
			}

		/*	Obtain the estimated delay.					*/
		bg_delay = op_dist_qwait_est (pkt_insertion_time, bg_mean_arrival_rate,
			&work_proc_state, proc_time, &queue_info_ptr->qwait_handle);

		/* Update the interarrival time distribution information	*/
		/* used in this background delay computation.				*/
		queue_info_ptr->mean_arrival_rate   = 1.0/work_proc_state.last_seen_ia_time;
		queue_info_ptr->intarrival_dist_ptr = work_proc_state.last_used_ia_dist_ptr;
		}

	FRET (bg_delay);
	}


OMSC_EXPORT double
oms_bkg_util_current_util_get (double current_time, OmsT_Bkg_Util_Info* bkg_util_info_ptr,
	OmsT_Bkg_Util_Queue_Info* queue_info_ptr)
	{
	double							current_bkg_util = 0.0;
	int								i;
	static int						long_interval_num     = -1;
	static int						long_interval_end_num = -1;
	OmsT_Bgutil_Traf_Config_Info*	the_traf_config_info_ptr;
	
	/**	Determine the current background utilization from	**/
	/**	the background utilization table. Move forward in	**/
	/**	the background utilization table until we have		**/
	/**	passed or equaled current time.						**/
	/** Rewind if necessary to a prior time.				**/
	FIN (oms_bkg_util_current_util_get (current_time, current_timebkg_util_info_ptr, queue_info_ptr));

	i = bkg_util_info_ptr->current_index;
	
	/* Rewind if necessary to a prior time.				*/
	/* We want current_time to be less than the time 	*/
	/* entry in the table (entries are valid starting	*/
	/* at the time in the table).						*/
	while (i >= 1)
		{
		if (current_time <= bkg_util_info_ptr->bkg_util_table [i].time)
			{
			/* Rewind. */
			bkg_util_info_ptr->current_index--;
			i--;
			}
		else
			{
			/* No need to rewind more. */
			break;
			}
		}
	
	while ((bkg_util_info_ptr->current_index < bkg_util_info_ptr->max_index) &&
		(current_time > bkg_util_info_ptr->bkg_util_table [bkg_util_info_ptr->current_index + 1].time))
		{
		if ((queue_info_ptr != OPC_NIL) &&
			((bkg_util_info_ptr->bkg_util_table [bkg_util_info_ptr->current_index].bkg_util == 0.0) &&
			(bkg_util_info_ptr->bkg_util_table [bkg_util_info_ptr->current_index + 1].bkg_util != 0.0)))
			{
			/*	We transitioned from zero background 	*/
			/*	utilization to some value. Create a new	*/
			/*	qwait handle as the old handle is not 	*/
			/*	usable.									*/

			/* First read the values of the related		*/
			/* simulation attributes if they have not	*/
			/* been already	read.						*/
			if (long_interval_num < 0)
				{
				/* They are not read yet. Retrieve them from the database.			*/
				the_traf_config_info_ptr = (OmsT_Bgutil_Traf_Config_Info *) 
					oms_data_def_entry_access ("Bgutil Traffic Config", "Bgutil Traffic Config");

				/* Make sure such an entry has been really made.					*/
				if (the_traf_config_info_ptr == OPC_NIL)
					{ 
					/* Entry is not made. Maybe the special object is not included.	*/
					/* Hence, use the default values.								*/
					long_interval_num     = 150;
					long_interval_end_num = 100;
					}
				else
					{
					/* We found the entry. Obtain the analytical/micro-sim balance.	*/
					long_interval_num     = the_traf_config_info_ptr->long_duration;
					long_interval_end_num = the_traf_config_info_ptr->micro_duration;
					}
				}

			/* Create a new qwait handle.				*/	
			queue_info_ptr->qwait_handle = op_dist_qwait_gg1_handle_create 
				(bkg_util_info_ptr->bkg_util_table [bkg_util_info_ptr->current_index + 1].time, 
				oms_bkg_util_return_constant, oms_bgutil_job_interarrival_compute,
				oms_bkg_util_long_interval_return_work_in_q, 0.0, long_interval_num, long_interval_end_num);
			}

		/*	Increment current index to go to the next entry*/
		/*	in the background utilization table.			*/
		bkg_util_info_ptr->current_index++;
		}

	/*	Handle the case where background utilization array 	*/
	/*	did not specify a time 0 value as the first entry.	*/
	if ((bkg_util_info_ptr->current_index == 0) && 
		(bkg_util_info_ptr->bkg_util_table [bkg_util_info_ptr->current_index].time != 0) &&
		(current_time < bkg_util_info_ptr->bkg_util_table [bkg_util_info_ptr->current_index].time))
		{
		/*	Set the background utilization to 0.0.		*/
		current_bkg_util = 0.0;
		}
	else
		{
		/*	Get the utilization from the table and convert	*/
		/*	from percentage.								*/
		current_bkg_util = bkg_util_info_ptr->bkg_util_table [bkg_util_info_ptr->current_index].bkg_util;
		}

	FRET (current_bkg_util);
	}


OMSC_EXPORT double
oms_bkg_util_return_exponential (void *state, double PRG_ARG_UNUSED(start_service_time))
	{
	OmsT_Bkg_Util_Work_Proc_State* 	work_proc_state_ptr;
	double							new_est_work;
	
	/*	Procedure used to pass into op_dist_qwait_create	*/
	/*	as the job_work_proc. Estimates the work for a new 	*/
	/*  estimation job as the mean of the explicitly		*/
	/*  modeled jobs.										*/
	FIN (oms_bkg_util_return_exponential (void *state, start_service_time));
	
	work_proc_state_ptr = (OmsT_Bkg_Util_Work_Proc_State*) state;
	new_est_work = oms_dist_exponential_outcome (work_proc_state_ptr->est_job_work_mean);

	FRET (new_est_work);
	}

OMSC_EXPORT double
oms_bkg_util_return_lognormal (void *state, double PRG_ARG_UNUSED(start_service_time))
	{
	OmsT_Bkg_Util_Work_Proc_State* 	work_proc_state_ptr;
	double							new_est_work;
	double							normal_mean, normal_stddev;
	double							cont_del, txn_del;
	
	/*	Procedure usewd to pass into op_dist_qwait_create	*/
	/*	as the job_work_proc. Estimates the work for a new 	*/
	/*  estimation job as the mean of the explicitly		*/
	/*  modeled jobs.										*/
	FIN (oms_bkg_util_return_lognormal (void *state, start_service_time));
	
	work_proc_state_ptr = (OmsT_Bkg_Util_Work_Proc_State*) state;

	/*	Transmission delays are modeled using exponential distribution.	*/
	txn_del = oms_dist_exponential_outcome (work_proc_state_ptr->work_overhead);

    /* If the standard deviation is zero, then the contention   */
	/* delay is zero.  Otherwise, it is calculated explicitly.  */
	if (work_proc_state_ptr->est_job_work_stddev == 0.0)
		{
		cont_del = 0.0;
		}
	else
		{
		/* 	Currently this procedure is mainly used by ethernet	*/
		/*	shared LAN models, and models the contention delay	*/
		/*	experienced by the packets using a lognormal		*/
		/*	distributuion. Since the total delay experienced by	*/
		/*	a packet consists of delays other than contention	*/
		/*	delay also (e.g., transmission delay for the bkutil	*/
		/*	"fake" packets.)									*/
		oms_dist_lognormal_parameters_get (work_proc_state_ptr->est_job_work_mean,
			work_proc_state_ptr->est_job_work_stddev*work_proc_state_ptr->est_job_work_stddev,
			&normal_mean, &normal_stddev);

		/*	Contention delays are modeled using lognormal distribution.	*/
		new_est_work = oms_dist_normal_box_mueller_outcome (normal_mean, normal_stddev);
		cont_del = oms_dist_lognormal_from_normal_outcome (new_est_work);
		}

	/*	Total work is teh sum of time taken for contending	*/
	/*	for the medium and transmitting the packet.			*/
	new_est_work = cont_del + txn_del;

	FRET (new_est_work);
	}

OMSC_EXPORT double
oms_bkg_util_return_constant (void *state, double PRG_ARG_UNUSED(start_service_time))
	{
	OmsT_Bkg_Util_Work_Proc_State* 	work_proc_state_ptr;
	double							new_est_work;
	
	/*	Procedure used to pass into op_dist_qwait_create	*/
	/*	as the job_work_proc. Estimates the work for a new 	*/
	/*  estimation job as the mean of the explicitly		*/
	/*  modeled jobs.										*/
	FIN (oms_bkg_util_return_constant (void *state, start_service_time));
	
	work_proc_state_ptr = (OmsT_Bkg_Util_Work_Proc_State*) state;
	new_est_work = work_proc_state_ptr->est_job_work_mean;
	
	FRET (new_est_work);
	}

OMSC_EXPORT double
oms_bkg_util_long_interval_return_work_in_q (void *state, double start_time, 
	double end_time, double work_in_q)
	{
	OmsT_Bkg_Util_Work_Proc_State* 	work_proc_state_ptr;
	double							background_work_in_q;
	
	/*	Procedure usewd to pass into op_dist_qwait_create		*/
	/*	as the long interval proc responsible for returning the	*/
	/*  work in the q after a long interval.					*/
	FIN (oms_bkg_util_return_constant (state, start_time, end_time, work_in_q));

	work_proc_state_ptr = (OmsT_Bkg_Util_Work_Proc_State*) state;

	/*	The "use_mm1" last argument in the following function	*/
	/*	call determines if constant packet processing (M/D/1)	*/
	/*	or exponentially distributed (M/M/1) processing is used	*/
	background_work_in_q = oms_bgutil_long_interval_bgutil_work_calc (start_time,
		end_time, work_in_q, work_proc_state_ptr->utilization,
		work_proc_state_ptr->est_job_work_mean, work_proc_state_ptr->processing_rate, 
		work_proc_state_ptr->use_mm1);

	FRET (background_work_in_q);
	}

OMSC_EXPORT void
oms_bkg_util_table_print (int num_entries, OmsT_Bkg_Util_Record* bkg_info_ptr)
	{
	int 			i;
	char			msg [256];

	/*	Prints the background utilization table.			*/
	FIN (oms_bkg_util_table_print (num_entries, bkg_info_ptr));

	for (i = 0; i < num_entries; i++)
		{
		if (i == 0)
			{
			printf ("\nBackground Utilization Table\n");
			printf ("==============================\n\n");
			printf (" Sim Time,    Utilization   \n");
			printf (" --------     -----------   \n\n");
			}
	
		sprintf (msg, "   %f,      %f  \n ",bkg_info_ptr [i].time, bkg_info_ptr [i].bkg_util);
		printf ("%s", msg);
		}

	FOUT;
	}




