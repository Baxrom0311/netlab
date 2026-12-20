/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/server_data.h (42281 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* server_data.h				*/
/* Definitions file for         */
/* Opnet Model Support package  */
/* server sub-package  			*/

/****************************************/
/* 	     Copyright (c) 1987-2008      	*/
/*		by OPNET Technologies, Inc.		*/
/*	   (A Delaware Corporation)     	*/
/*	3400 International Drive,  N.W  	*/
/*	   Washington, D.C., U.S.A.     	*/
/*	     All Rights Reserved.       	*/
/****************************************/

#ifndef _SERVER_DATA_H_INCL_
#define _SERVER_DATA_H_INCL_

/**
 ** This file contains non-public portions of the Server API. These
 ** are not part of the API, and may change without notice.
 **/

/** Include Directives **/
#include <oms_qm.h>
#include <oms_dim_stat_support.h>

/* Defines the structure of a server definition as stored in    */
/* an external file.                                            */
#include "server_definition_record.h"

#if defined (__cplusplus)
extern "C" {
#endif

/** -------- Data Structures --------- **/

/* Memory persistence definitions */
#define SERVERC_MEMORY_UNTIL_COMPLETION	(-1)	/* Memory remains until job is complete 			*/
#define SERVERC_MEMORY_UNTIL_END		(-2)	/* Memory remains until the simulation is complete 	*/

#define SERVERC_MAXIMUM_PRIORITIES		(10)	/* Maximum number of priority levels implemented 	*/ 

#define SERVERC_INSTANCES_UNLIMITED		(-1)
#define SERVERC_INSTANCES_NONE			(0)

#define	SERVERC_END_TIME_END_OF_SIM		(-1)


typedef enum
	{
	ServerC_Connection_Queue_Requests=0,
	ServerC_Connection_Reject
	} ServerT_Connection_Policy;

typedef enum
	{
	ServerC_Disk_Operation_Read,
	ServerC_Disk_Operation_Write,
	ServerC_Disk_Operation_Page_Read,
	ServerC_Disk_Operation_Page_Write
	} ServerT_Disk_Operation;


typedef enum
	{
	ServerC_Disk_Raid_None=0, 
	ServerC_Disk_Raid_0, 
	ServerC_Disk_Raid_1, 
	ServerC_Disk_Raid_0plus1, 
	ServerC_Disk_Raid_5,
	ServerC_Disk_Raid_5_Read_Verify
	} ServerT_Disk_Raid;

typedef enum
	{
	ServerC_Dispatch_Complete=0,
	ServerC_Dispatch_Close,
	ServerC_Dispatch_Run,
	ServerC_Dispatch_Abort
	} ServerT_Dispatch_Transitions;

typedef enum
	{
	ServerC_Mode_Simple=0,		/* This uses OMS resource functions only		*/
	ServerC_Mode_Detailed,		/* Use this mode for advanced server modeling	*/
	ServerC_Mode_Mainframe      /* Use this mode for mainframe modeling        	*/
	} ServerT_Mode;

typedef enum
	{
	ServerC_Scheduler_Round_Robin=0,	/* Non-preemptive scheduler				*/
	ServerC_Scheduler_Preemptive		/* Preemptive version					*/
	} ServerT_Scheduler;

typedef enum
    {
    ServerC_Disk_New_IO_Request=0,
    ServerC_Remote_Storage_Data_Get,
    ServerC_Remote_Storage_Data_Obtained
    } ServerT_Disk_Process_Intrpt_Code;

#define ServerC_Remote_Disk_Access_Job_Name    "remote_access"

/**************** Forward Reference	********************/
struct ServerT_Disk_Ici;
struct ServerT_Local_Storage;
struct ServerT_Storage_Partition_Description;

/* A description of the portion of a process/pager's access to a specific disk */
typedef struct
	{
	int			storage_index;			/* Index of the disk in the disk table		*/
	char *		storage_name;			/* The name of the disk						*/
	double		ratio;					/* Portion of I/O on this disk (0.0 - 1.0)	*/
	} ServerT_Storage_Usage;

/* A description of the calibration values used at the job level	*/
typedef struct
	{
	double				m_io_delay_scaling_factor;
	OmsT_Dist_Handle	m_completion_delay_dist_hdl;
	
	/* more to be added some time soon	*/
	} ServerT_Calibration;
	
/* Description of a single Job Thread */
typedef struct
	{
	int		id;
	int		weight;		
	} ServerT_Thread;

/* Description of ALL the Threads in a Job */
typedef struct
	{
	int						num_threads;
	int						total_weight;
	ServerT_Thread**		threads_pptr;		
	} ServerT_Job_Threads;

/* Definition of the data structure used to describe a 'job' */
typedef struct
	{
	int					index;				/* Index into the job table (job_type)				*/

	/********************************************************************************************/
	/* Attributes global to all servers defined in the server_config object 					*/
	/********************************************************************************************/
	char *				job_name;			/* User-supplied job name							*/
	char *				job_class;			/* Class used for scaling							*/
	char *				measured_system;	/* Name of server on which measurements were taken	*/
	OmsT_Dist_Handle	cpu_time;			/* Normalized cpu requirements						*/
	OmsT_Dist_Handle	page_faults;		/* Page faults invoked by the task					*/
	OmsT_Dist_Handle	disk_reads;			/* Number of reads									*/
	OmsT_Dist_Handle	disk_writes;		/* Number of writes									*/
	OmsT_Dist_Handle	read_block_size;	/* Size of read										*/
	OmsT_Dist_Handle	write_block_size;	/* Size of write									*/
	OmsT_Dist_Handle	memory_size;		/* Maximum amount of memory used, including RSS+swap*/
	OmsT_Dist_Handle	rss;				/* Resident Set Size (also Working Set Size)		*/
											/* maximum of actual memory used (not in swap)		*/
	OmsT_Dist_Handle	memory_persistence;	/* when the memory is actually released				*/


	/********************************************************************************************/
	/* Attributes local to a specific server allocated in the server_dispatch object 			*/
	/********************************************************************************************/
	char *				cpu_partition_name;
	int					cpu_partition_index;
	int					job_priority;		/* Usually a constant value							*/

	ServerT_Calibration	calibration_settings; 	/* All the calibration values will be  			*/
												/* stored in this member variable.				*/

	ServerT_Storage_Usage **	read_partn_distributions; /* How reads are distributed across 	*/
	int							num_read_partn_distributions;	/* storage partitions			*/

	ServerT_Storage_Usage **	write_partn_distributions; /* How writes are distributed across */
	int							num_write_partn_distributions;	/* storage partitions			*/

	int					inactive_job;		/* True if no instances of this job are to be		*/
											/* created. Requests to create instances will be	*/
											/* rejected.										*/
    int					once_only;			/* True if the job is only to be started once		*/
	double				start_time;			/* The start time, 0 implies start of simulation	*/
	OmsT_Dist_Handle	interarrival;		/* Job interarrival time							*/
	int					num_instances;		/* Number of Instances to be created			 	*/
	double				end_time;			/* The end time, -1 implies end of simulation. No 	*/
											/* new instances are to be created beyond this time	*/
											/* Currently executing instances may run beyond 	*/
											/* this time.										*/
											
											/* The 'end time' and the 'number of instances' 	*/
											/* values are used using the policy 'which ever 	*/
											/* occurs earlier'.									*/
	
	ServerT_Connection_Policy	connection_policy;	/* What to do when limit is reached			*/
	int					connection_limit;	/* Maximum number of simultaneous connections		*/
	OmsT_Dist_Handle	interprocess;		/* Time between processes							*/

	ServerT_Job_Threads*	job_threads_ptr;
	
	/********************************************************************************************/
	/* These are not attribute items, but are global to all instances of this job				*/
	/********************************************************************************************/
	double				scaling_factor;		/* Scaling factor computed from class info			*/
	int					active_count;		/* The number of instances active					*/
	int					total_instance_count;	/* The number of instances created so far	 	*/

	/* The decimal part of the number of IO	is stored and added to the 							*/
	/* number of IOs drawn the next time.														*/
	double				n_reads_decimal_residue;		/* Decimal residue of number of read IO */
	double				n_writes_decimal_residue;		/* Decimal residue of num. of write IOs	*/
	double				n_page_faults_decimal_residue;	/* Decimal residue of num. of PFs		*/

	/* The stat handles for recording jobs instances that are rejected.							*/
	Stathandle			stat_instances_rejected_at_startup;
	OmsT_Dim_Stat_Handle	stat_instances_rejected_at_startup_by_job;
	
	} ServerT_Job;


/* Desciption of an individual server's paging system */
typedef struct
	{
	OmsT_Dist_Handle			cpu_time;				/* Normalized cpu requirements			*/
	OmsT_Dist_Handle			storage_reads;			/* Number of reads						*/
	OmsT_Dist_Handle			storage_writes;			/* Number of writes						*/
	int							page_size;				/* Size of read/write					*/
	double						hard_faults;			/* (hard faults) / (page faults)		*/
	ServerT_Storage_Usage **	storage_distributions;	/* How read/writes distributed across 	*/
														/* storage partitions					*/
	int							num_storage_distributions;

	/* These are not attribute items, but are used during execution */
	double						scaling_factor;	/* Scaling factor computed from default class	*/
	} ServerT_Paging_System;

/* The Operating System definitions, with CPU partitioning different CPU partitions		*/
/* can run different OSs, hence the OS definition is being separated from the Server	*/
/* definitions. The server definition will now carry information about the number of 	*/
/* CPUs installed, the benchmarks and the OS information on which the benchmarking 		*/
/* programs were run.																	*/
typedef struct
	{
	char * 				osname;		/* Name of the Operating System	*/
	double				maxslice;	/* The timeslice used by the OS	*/
	ServerT_Scheduler	scheduler;	/* The Scheduler used by the OS	*/
	} ServerT_OS_Description;

/* Server information as obtained from the server_definer process model */
typedef struct
	{
	char *						name;		/* Used to describe the server						*/
	int							n_cpus;		/* The number of CPUs on the server					*/
	char *						osname;		/* The OS used for Benchmarking						*/
	double						maxslice;	/* The largest slice of time a job may have the CPU */
	ServerT_Scheduler	scheduler;	/* The type of scheduler used by the server			*/
	List *						benchmarks;	/* A list of ServerT_CPU_Rating objects				*/
	} ServerT_Server_Description;

/* A single server CPU benchmark */
typedef struct
	{
	char *		class_name;			/* Used to specify the rating value used	*/
	double		performance;		/* The user defined performance rating		*/
	} ServerT_CPU_Rating;

/* A complete description of a disk drive, including the interface to which it	*/
/* is connected, and the RAID group to which it belongs							*/
typedef struct
	{
	int					index;
	char *				name;
	double				average_seek;
	double				maximum_seek;
	double				average_latency;
	double				maximum_latency;
	int					transfer_rate;
	double				cache_hit_ratio;

	/* The following variables are not currently being set, but not being used. */
	int					num_cylinders;
	int					num_heads;
	double				capacity;
	} ServerT_Disk;

typedef struct
	{
	int						index;
	ServerT_Disk **			disks_on_channel;
	int						num_disks_on_channel;
	} ServerT_Disk_Interface_Channel;

/* Description of a hardware disk interface */
typedef struct
	{
	int								index;
	char *							name;
	double							transfer_rate;
	double							cache_hit_ratio;
	int								SSA;

	ServerT_Disk_Interface_Channel*	iface_channels;	/* A Interface is made up of multiple Interface	*/
													/* Channels (aka Disk Configuration).			*/
													/* Each Disk Configuration is a list of disks.	*/
	int								num_iface_channels;
	
	struct ServerT_Local_Storage *	local_storage_subsystem;	/* the local storage subsystem 		*/
														 		/* that houses	this interface.		*/
	} ServerT_Disk_Interface;

/* The processing queue used by a disk interface channel */
typedef struct
	{
	struct ServerT_Disk_Ici *	iface_chan_processor;

	List *						bus_requests;

	OmsT_Dim_Stat_Handle		stat_iface_chan_queue_length;
									/* The number of jobs waiting for a given interface	*/
									/* channel bus										*/

	OmsT_Dim_Stat_Handle *		stat_iface_chan_q_length_by_job;
									/* The number of jobs of a given type waiting for 	*/
									/* this channel										*/
	int *						iface_chan_q_length_by_job;
									/* maintains the number of jobs of each type  		*/
									/* waiting for service at each interface channel.	*/

	OmsT_Dim_Stat_Handle		stat_iface_chan_utilization;
									/* A measure of the utilization of an interface 	*/
									/* channel bus										*/
	OmsT_Dim_Stat_Handle *		stat_iface_chan_util_by_job;
									/* A measure of the utilization of the interface 	*/
									/* channel											*/

	OmsT_Dim_Stat_Handle		stat_iface_bus_wait_time;
									/* The amount of time spent by jobs waiting to grab	*/
									/* this channel bus.								*/
	OmsT_Dim_Stat_Handle *		stat_iface_bus_wait_time_by_job;
									/* The amount of time spent by each job waiting to	*/
									/* grab this channel bus.							*/
	} ServerT_Interface_Channel_Queue;

/* Queues requests to access a SSA disk interface	*/
typedef struct
	{
	int							active_reads;  	
									/* active_reads can take the value of 0, 1, 2		*/
									/* In case of SSA: values signifies the following 	*/
									/* 0 - both the read interface channels are free	*/
									/* 1 - one read interface channel is free			*/
									/* 2 - both read iface channels busy, queue request	*/
	struct ServerT_Disk_Ici *	read_chan_processor [2];

	int							active_writes; 	
									/* active_writes can take the value of 0, 1, 2		*/
									/* 0 - both the write interface channels are free	*/
									/* 1 - one write interface channel is free			*/
									/* 2 - both write interface channels busy, q request*/
	struct ServerT_Disk_Ici *	write_chan_processor [2];

	List *						bus_requests;

	OmsT_Dim_Stat_Handle		stat_iface_bus_wait_time;
									/* The amount of time spent by jobs waiting to grab	*/
									/* this channel bus.								*/
									/* In case of SSA only one stat represents all the	*/
									/* (four) channels.									*/
	OmsT_Dim_Stat_Handle *		stat_iface_bus_wait_time_by_job;
									/* The amount of time spent by each job waiting to	*/
									/* grab this channel bus.							*/
	} ServerT_SSA_Interface_Queue;

/* Representation of a disk interface	*/
typedef struct
	{
	int									SSA;	/* set to OPC_TRUE for a SSA interface	*/

	/* Variables used in case of a non-SSA interface	*/
	ServerT_Interface_Channel_Queue *	iface_chan_queue;
	int									num_iface_channels;
	int									num_free_channels;
	
	/* SSA interface 	*/
	ServerT_SSA_Interface_Queue *		ssa_iface_queue;

	/* Variables common to SSA, as well as, non-SSA interfaces	*/
	OmsT_Dim_Stat_Handle				stat_iface_queue_length;
											/* The total number of jobs waiting for this	*/
											/* interface's interface channel bus.			*/
	int									iface_q_length;
											/* Maintains the sum of all the interface		*/
											/* channel queue lengths.						*/

	OmsT_Dim_Stat_Handle *				stat_iface_q_length_by_job;
											/* The number of jobs of a given type waiting	*/
											/* for this interface's interface channel bus	*/
	int *								iface_q_length_by_job;
											/* maintains the number of jobs of each type  	*/
											/* waiting for service at this interface's 		*/
											/* interface channels.							*/

	OmsT_Dim_Stat_Handle				stat_iface_chan_max_queue_length; 
											/* The maximum number of jobs waiting on this 	*/
											/* interface's interface channels 				*/
	int									max_iface_chan_q_length;
											/* The length of the interface channel queue 	*/
											/* with most number of requests.				*/

	OmsT_Dim_Stat_Handle *				stat_iface_chan_max_q_length_by_job;
											/* The maximum number of jobs of a given job 	*/
											/* type waiting on this interface's interface 	*/
											/* channels.									*/
	int *								max_iface_chan_q_length_by_job;
											/* The maximum number of jobs on any given type	*/
											/* enqueued in any of the interface channels.	*/

	OmsT_Dim_Stat_Handle				stat_iface_utilization;
											/* A measure of the utilization of this 		*/
											/* interface.									*/
	OmsT_Dim_Stat_Handle *				stat_iface_util_by_job;
											/* A measure of the utilization of an interface	*/
											/* bus for a given job type						*/
	int *								num_iface_chans_in_use_by_job;
											/* stores the number of channels used by each	*/
											/* job type.									*/
	} ServerT_Interface_Queue;

/* A local storage subsystem has a number of disk interfaces to which disks are attached	*/
typedef struct ServerT_Local_Storage
	{
	int							maximum_physical_io;		/* The former maximum_blocksize	*/
	ServerT_Disk_Interface **	disk_ifaces;			/* The disk interfaces configured  	*/
	int							num_disk_ifaces;
	} ServerT_Local_Storage;

/* A RAID group consists of a number of disks on a single interface */
typedef struct
	{
	char *						name;
	ServerT_Disk_Interface *	iface;
	int							iface_channel_index;
	List *						raid_disks;
	} ServerT_Disk_Raid_Group;

/* Every disk needs to know the interface to which it belongs */
typedef struct
	{
	ServerT_Local_Storage *		local_storage_subsystem;
	ServerT_Disk_Interface *	iface;
	int							iface_channel_index;
	ServerT_Disk *				disk;
	} ServerT_Disk_Table_Entry;

/* This is used when passing portions of a job between the processing modules */
typedef struct
	{
	Prohandle				node;
	double					cpu_time;			/* Amount of CPU time required by this step		*/
	ServerT_Disk_Operation	operation;			/* Either a read or write for the disk subsystem*/
	double					calibration_time;	/* Delay used to calibrate model				*/
	int						intrpt_code;
	} ServerT_Job_Step;


/* A complete description of the jobs processing system */
typedef struct
	{
	ServerT_Job **				job_table;
	int							job_table_size;
	ServerT_Paging_System **	paging_systems_pptr; /* each CPU Partition has its own paging system	*/
	Prohandle 					dispatch_object;
	Prohandle 					cpu_object;
	Prohandle 					disk_object;
	} ServerT_Job_Table;

/* A self-contained job description */
typedef struct
	{
	int						dynamic_job;		/* boolean value */
	ServerT_Job_Table *		job_table_handle;
	ServerT_Job *			job_ptr;
	} ServerT_Job_Type;

/* All the information required to handle a single job instance */
typedef struct
	{
	int							instance;
	int							first_run;
	double						portion_complete;
	List *						node_list;
	ServerT_Job_Type *			job_type_handle;
	Boolean						job_aborted;		/* Indicates if this job has been aborted			*/

	/****** BEGIN: variables needed to support parallel execution of portions of this instance		*****/

	/* Variables that maintain thread-related information	*/
	int							next_thread_id;
	int							active_thread_count;
	PrgT_String_Hash_Table *	active_threads;

	double						start_processing_time; /* holds start time of the first active thread	*/
	double						total_elapsed_time; /* maintains the sum of times while at least one  	*/
													/* thread of this instance was being processed    	*/

	Boolean						job_instance_queued; /* If the job instance limit has been reached		*/
													 /* and this instance has been queued, all threads	*/
													 /* of this instance should be queued				*/	
	double						startup_wait_time; /* Amount of time this job instance spent in the 	*/
												   /* startup queue.									*/
	
	List *						thread_completion_evhdls; /* list of thread completion event handles 	*/

	Boolean						write_completion_stats; /* completion stats and other post completion 	*/
														/* processing should happen only first time  	*/
														/* a job instance completes it processing     	*/

	Boolean						process_partial_after_job_complete; /* A process partial job request	*/
														/* has been received for a job instance after	*/
														/* it's "portion_complete" is >= 100			*/

	List *						post_completion_threads; /* Threads that arrive after (portion_complete	*/
														 /* is >= 100 and there are active threads) are	*/
														 /* queued in this list. When the last active	*/
														 /* thr completes, these threads are completed	*/

	Boolean						close_after_last_active_thread_completes; /* If Oms_Server_Close_Job is	*/
														/* called while there were other active threads	*/
														/* of the instance in the system, this flag is	*/
														/* set to indicate that once the last active	*/
														/* thread completes, close the job instance		*/

	/****** End: variables needed to support parallel execution of portions of this instance		*****/

	/****** BEGIN: variables needed to support cached writes	******/
	
	int							num_cached_writes_being_processed;	/* The number of storage partition	*/
																	/* writes that were cache, and are	*/
																	/* still being pocessed.			*/

	Boolean						close_after_last_cached_write_completes;  /* If Oms_Server_Close_Job is	*/
														/* called while there are cached writes that 	*/
														/* were still being processed, this flag is set	*/
														/* to indicate that once the last cached write	*/
														/* completes, close the job instance.			*/
	
	Boolean						write_storage_completion_stats;	/* Total completion and CPU compl stats	*/
																/* have been written, however since		*/
																/* there were cached writes being 		*/
																/* processed, the storage partition		*/
																/* compl stats have not been written	*/
																/* Write once all cached writes complete*/
	
	/* stathandles registered by the server_dispatch process model, to be	*/
	/* used only when write_storage_completion_stats is set to OPC_TRUE		*/
	Stathandle					stat_storage_response_time;
	OmsT_Dim_Stat_Handle		job_stat_storage_response_time;
	Stathandle					stat_storage_elapsed_time;
	OmsT_Dim_Stat_Handle		job_stat_storage_elapsed_time;
	Stathandle					stat_storage_interface_bus_wait;
	OmsT_Dim_Stat_Handle		job_stat_storage_interface_bus_wait;
	Stathandle					stat_storage_wait_time;
	OmsT_Dim_Stat_Handle		job_stat_storage_wait_time;
	Stathandle					stat_storage_service_time;
	OmsT_Dim_Stat_Handle		job_stat_storage_service_time;

	/****** END: variables needed to support cached writes	******/

	/****** BEGIN: variables needed to support replication	******/

	int							num_replications_being_processed;	/* The number of storage partition	*/
														/* writes that initiated replication operation 	*/
														/* and are still being pocessed.				*/

	Boolean						close_after_last_replication_completes;  /* If Oms_Server_Close_Job is	*/
														/* called while there are writes(that initiated	*/
														/* replications) were still being processed, 	*/
														/* this flag is set to indicate that once the 	*/
														/* last such write completes, close the job		*/
														/* instance.									*/		
	
	/****** END: variables needed to support replication	******/

	/* Stat information set when created */
	/* The following are set when the job instance is created, and do not change there after */
	double						cpu_total_requirement;
	double						cpu_segment_size;
	int							disk_reads;
	int							disk_writes;
	int							hard_faults;
	int							soft_faults;
	double						creation_time;

	/* The following are updated as the job passes through the various processing stages	*/
	double						cpu_service_time;
	double						cpu_elapsed_time;
	double						cpu_wait_time;
	double						disk_response_time;
	double						disk_elapsed_time;
	double						disk_interface_bus_wait_time;
	double						disk_wait_time;
	double						disk_service_time;
	double						disk_logical_service_time;
	double						actual_memory_size;		/* current memory size			*/
	double						actual_rss;				/* current rss					*/
	Boolean						inform_process_only_after_last_thread_completes;
	} ServerT_Job_Instance;

/* This struct carries control information with each thread of processing	*/
/* Threads are created with Oms_Server_Process_Partial_Job is called		*/
typedef struct
	{
	int							thread_id;

	Prohandle					submitting_proc;
	void *						job_data;

	/* Even the job instance and step list should have been part of this structure, however the */
	/* job instance and steplist (aka nodelist) will continue to be carried by the ICI. 		*/
	/* But it has to be kept in mind that instance and nodelist are associated with a thread.	*/
	} ServerT_Thread_Data;

/** ICI structures **/
/* These are used to pass information between states */


/* Each job step (CPU or Disk) is associated with the following	*/
typedef struct
	{
	Ici *					iciptr;			/* The ICI associated with this job				*/

	/* The following elements are transitory, and are not passed between nodes	*/
	ServerT_Job_Instance *	job_handle;		/* Index into the job description table			*/
	ServerT_Job *			job_desc;

	double					arrival_time;	/* Time when this step started, used for stats	*/												
	
	double					cpu_time;		/* The amount of cpu time required by this step	*/
	double					calibration_time; 	/* Delay used to calibrate model			*/

	ServerT_Disk_Operation	operation;		/* The type of disk operation to be performed	*/
												/* by this step									*/
	
	Boolean					cached_write_op;	/* Set to treu if this write operation to a	*/
												/* storage partition has been cached		*/
	
	double					enqueue_time;	/* The time a job was placed on a queue, used	*/
											/* for stats reporting							*/
											/* Since a ServerT_Job_Ici is associated 		*/
											/* each job step:								*/
											/* - in server_cpu: wait time in CPU partn Q	*/
											/* - in server_disk: wait time in disk or		*/
											/*   disk interface queues.						*/

	Evhandle				event_handle;	/* Used to record self interrupt handles		*/
											/* Since a ServerT_Job_Ici is associated 		*/
											/* each job step:								*/
											/* - in server_cpu for job completion evhdl		*/
											/* - in server_disk for measured io 			*/
											/*   completion event handle.					*/	
	
	int						partn_index;	/* Index of primary partition (for replication)	*/
	
	/* The following counts keep track of where we are in the replication operation	*/
	Boolean					write_to_primary_completed;	/* Write to primary partition is	*/
														/* also complete.					*/
	int						num_rep_wr_no_wait;	/* Number of active Replication ops of type	*/
												/* Replicate-Write, don't wait for compl	*/			
	int						num_rep_wr_wait;	/* Number of active Replication ops of type	*/
												/* Replicate-Write, wait for compl			*/			
	int						num_wr_rep_no_wait;	/* Number of active Replication ops of type	*/
												/* Write-Replicate, don't wait for compl	*/			
	int						num_wr_rep_wait;	/* Number of active Replication ops of type	*/
												/* Write-Replicate, wait for compl			*/			
	int						num_sim_no_wait;	/* Number of active Replication ops of type	*/
												/* Simultaneous, don't wait for compl		*/			
	int						num_sim_wait;		/* Number of active Replication ops of type	*/
												/* Simultaneous, wait for compl				*/	
	
	Boolean					wait_reps_completion_handled;	/* Once all the replications	*/
													/* that had requested awaiting completion	*/
													/* are complete and the required processing	*/
													/* done, this flag is set to OPC_TRUE.		*/
	} ServerT_Job_Ici;

/* The shared part of the Disk ICI. It is used to synchronize different disk task in different disk. */
typedef struct
	{
	int task_left;						/* Remaining disk tasks to be executed */
	double spar_service_time[3];		/* Storage partition service time. The first array element
										   is the actual service time to be applied, and the next
										   two elements are service time used in two RAID 0 sets,
										   if applicable. */
	double spar_wait_time[3];	   		/* Storage partition wait time. The first array element
										   is the actual wait time to be applied, and the next
										   two elements are wait time used in two RAID 0 sets,
										   if applicable. */
	double spar_iface_wait_time[3];		/* Storage partition interface wait time. The first array
										   element is the actual wait time to be applied, and the
										   next two elements are wait time used in two RAID 0 sets,
										   if applicable. */
	double spar_response_time[3];	   	/* Storage partition response time. The first array element
										   is the actual response time to be applied, and the next
										   two elements are response time used in two RAID 0 sets,
										   if applicable. */
	} ServerT_Disk_Ici_Share_Obj;

/* Each storage partition operation (local and measured) is associated with the following	*/
typedef struct ServerT_Disk_Ici
	{
	ServerT_Job_Ici *								jobptr;

	ServerT_Disk_Operation							operation;

	struct ServerT_Storage_Partition_Description *	storage_partn;
	ServerT_Disk *									disk;
	ServerT_Disk_Interface *						iface;
    int												iface_channel_index;
	int												logical_io_blocksize;
	int												blocksize;
	int												num_transfers;
	int												last_transfer_size;
	int												set_i;
	double											disk_service_time;
	double											disk_wait_time;
	double											iface_wait_time;
    double											iface_enqueue_time;
	double											disk_response_time;
	ServerT_Disk_Ici_Share_Obj*						share_obj_ptr;
	} ServerT_Disk_Ici;

/* Reserved values for the start and end cpu index numbers, that define a range of CPUs		*/
#define SERVERC_FIRST_AVAILABLE 	(-3)
#define SERVERC_FIRST_UNASSIGNED	(-2)
#define SERVERC_ALL_UNASSIGNED  	(-1)
#define SERVERC_LAST_AVAILABLE		(-4)
#define SERVERC_LAST_UNASSIGNED		(-3)
#define SERVERC_SINGLE_PROCESSOR	(-2)

/* A range of CPUs to belong to a CPU partition	*/
typedef struct
	{
	int 		start_index;
	int			end_index;
	} ServerT_CPU_Range;

/* a CPU partition is defined as a set of CPUs. And has its own OS and paging system	*/
typedef struct
	{
	char *					partition_name;
	int						partition_index; 			/* The index in the partitions array	*/
	ServerT_CPU_Range *		partition_cpus;
	int						partition_cpu_list_size;
	char *					partition_os;
	ServerT_Paging_System *	partition_paging_system;
	} ServerT_CPU_Partition_Description;

/* Data associated with a CPU partition during run time	*/
typedef struct
	{
	char *					partition_name;
	int						partition_index;

	int *					partition_cpus;			/* The indices of CPUs and the number	*/
	int						partition_num_cpus;		/* of CPUs belonging to this partition 	*/
	int						partition_round_robin_index;	/* stores the index of the next */
															/* partn CPU to be dispatched.	*/

	char *					partition_os;			/* The OS running on this Partition	*/
    double                 	partition_maxslice;   	/* The timeslice used by the OS 	*/
	ServerT_Scheduler   	partition_scheduler; 	/* The Scheduler used by the OS 	*/

	ServerT_Paging_System *	partition_paging_system;

	List *					partition_wait_queue [SERVERC_MAXIMUM_PRIORITIES];
	int						partition_waiting_job_count;
	int						partition_num_free_cpus;
	int						partition_highest_prio_proc;

	int *					partition_job_types;
	int						partition_num_jobs;

	} ServerT_CPU_Partition;

/* Meta data associated with a CPU	*/
typedef struct
	{
	int						cpu_index;

	List*					belongs_to_partitions; 	/* used while parsing the configuration 	*/
													/* and copied into an dynamically allocated	*/
													/* array once the Partitions sharing the	*/
													/* CPU is identified.						*/

	int						cpu_num_partitions;		/* number of partitions sharing this CPU	*/
	int*					cpu_sharing_partitions;

	ServerT_Job_Ici*	cpu_state;				/* The job currently being processed on */
													/* this CPU, OPC_NIL if CPU is idle		*/
	int						flags;					/* could be used later for taking CPUs offline	*/
	} ServerT_CPU;

/* Storage Partitions can be of three types: Local, Remote or Measured	*/
typedef enum
	{
	ServerC_Storage_Partition_Local = 0,
	ServerC_Storage_Partition_Measured,
	ServerC_Storage_Partition_Remote
	} ServerT_Storage_Partition_Type;

/* A disk belonging to a local storage partition	*/
typedef struct
	{
	char	*disk_name;
	int		disk_index;
	int		raid_allocation;
	} ServerT_Storage_Partition_Disk_Info;

/* Currently only HARDWARE implementation is supported	*/
typedef enum
	{
	ServerC_Hardware_RAID_Implementation = 0,
	ServerC_Software_RAID_Implementation
	} ServerT_RAID_Implementation_Type;

/* Local storage partition definition	*/
typedef struct
	{
	ServerT_Storage_Partition_Disk_Info*	disks;
	int										num_disks;
	ServerT_Disk_Raid						raid_configuration;
	int										raid_stripe_size;
	double									io_delay_scaling_factor;
	OmsT_Dist_Handle						access_dist;
#if 0
	ServerT_RAID_Implementation_Type		raid_implementation;
	char *									raid_access_job_name;
#endif
	} ServerT_Storage_Partition_Local;

/* Constant used for the I/O Delay Calibration attribute	*/
#define SERVERC_USE_JOB_DELAY_SCALING_FACTOR	-1.0

/* Measured storage partition definition	*/
typedef struct
	{
	OmsT_Dist_Handle		access_time_dist;
	double					transfer_rate;
	} ServerT_Storage_Partition_Measured;

#if 0
/* Currently iSCSI and FC are the only remote access methods allowed	*/
typedef enum
	{
	OmsC_Remote_Partition_Access_Type_iSCSI = 0, /* aka Block Access */
	OmsC_Remote_Partition_Access_Type_FC
	} OmsT_Remote_Partition_Access_Type;
#endif

/* Currently iSCSI and FC are the only remote access methods allowed	*/
typedef enum
	{
	ServerC_RSA_Method_iSCSI = 0, /* aka Block Access */
	ServerC_RSA_Method_FC
	} ServerT_RSA_Method;

/* Remote storage partition definition	*/
typedef struct
	{
	char *				server_name; 		/* The remote server name					*/
	char *				partition_name; 	/* The partition name on the remote server	*/
	ServerT_RSA_Method	access_method; 		/* Currently either iSCSI or FC				*/
	char *				access_proto_name; 	/* Protocol depends on access method		*/
	OmsT_Qm_Tos			tos;				/* The type of service requested			*/
	} ServerT_Storage_Partition_Remote;

/****** Replication-related information	******/

/* The types of replications allowed, specify the order of writing to 	*/
/* primary partition and the replication operation.						*/
typedef enum
	{
	ServerC_Write_Replicate = 0, 		/* Write to the primary partition before initiating replication	*/
	ServerC_Replicate_Write,			/* Replicate first and then write to the primary partition		*/	
	ServerC_Replication_Simultaneous	/* Initiate both the replication operation and the write to the	*/
										/* primary partition at the same time.							*/
	} ServerT_Replication_Method;

/* Information associated with each remote storage partition to which writes are to be replicated	*/
typedef struct
	{
	char *						server_name; 	/* The remote server name					*/
	char *						partition_name; /* The partition name on the remote server	*/
	ServerT_RSA_Method			access_method; 	/* Currently either iSCSI or FC				*/
	char *						access_proto_name; 	/* Protocol depends on access method	*/
	OmsT_Qm_Tos					tos;			/* The type of service requested			*/
	
	ServerT_Replication_Method	rep_method;			/* The replication method to be used.	*/	
	Boolean						await_completion;	/* Should we wait for the replication	*/
													/* operation to complete, in order to 	*/
													/* mark storage partition write as 		*/
													/* complete.							*/	
	} ServerT_Replication_Partition_Info;

#if 0
	} OmsT_Replication_Individual_Partition_Info;
#endif

/* Maintains a list of remote storage partitions to which writes are to be replicated.	*/
/* Orders the partition information according to the replication method and according	*/
/* to the "Await Completion" configuration.												*/
typedef struct
	{
	int										num_rep_write_no_wait;
	ServerT_Replication_Partition_Info **	rep_write_no_wait;
	
	int										num_rep_write_wait;
	ServerT_Replication_Partition_Info **	rep_write_wait;
	
	int										num_write_rep_no_wait;
	ServerT_Replication_Partition_Info **	write_rep_no_wait;
	
	int										num_write_rep_wait;
	ServerT_Replication_Partition_Info **	write_rep_wait;
	
	int										num_simultaneous_no_wait;
	ServerT_Replication_Partition_Info **	simultaneous_no_wait;
	
	int										num_simultaneous_wait;
	ServerT_Replication_Partition_Info **	simultaneous_wait;
	} ServerT_Replication;

/* Storage partition definition	*/
typedef struct ServerT_Storage_Partition_Description
	{
	char *									partition_name;
	int										partition_index;
	
	Boolean									write_caching; 	/* set to TRUE if write caching is enabled	*/
	
	ServerT_Replication *					replication_info;	/* Carries the replication information	*/
															/* If set to OPC_NIL, indicates that this	*/
															/* partition has not requested replication	*/

	ServerT_Storage_Partition_Type			partition_type;	/* One of Local/Measured or Remote	*/
	
	ServerT_Storage_Partition_Local *		local_storage;
	ServerT_Storage_Partition_Measured *	measured;
	ServerT_Storage_Partition_Remote *		remote_storage;	

	int 									num_operations;
	double									total_io_response_time;
	} ServerT_Storage_Partition_Description;

/* The type of remote storage access request	*/
typedef enum
	{
	ServerC_RSA_Type_Primary,					/* Not an replication operation						*/

	ServerC_RSA_Type_Replicate_Write_Wait,		/* Replication operation of type Replicate-Write,	*/
   												/* and wait for completion of replication			*/

	ServerC_RSA_Type_Replicate_Write_No_Wait,	/* Replication operation of type Replicate-Write,	*/ 
												/* don't wait for completion of replication			*/

	ServerC_RSA_Type_Write_Replicate_Wait,		/* Replication operation of type Write-Replicate,	*/
   												/* and wait for completion of replication			*/

	ServerC_RSA_Type_Write_Replicate_No_Wait,	/* Replication operation of type Write-Replicate,	*/
   												/* don't wait for completion of replication			*/

	ServerC_RSA_Type_Simultaneous_Wait,			/* Replication operation of type Simultaneous,	 	*/
												/* wait for completion of replication				*/

	ServerC_RSA_Type_Simultaneous_No_Wait		/* Replication operation of type Simultaneous,		*/ 
												/* don't wait for completion of replication			*/
	} ServerT_RSA_Type;

/* Ici asscoaited with a remote storage access operation	*/
typedef struct
    {
    ServerT_Storage_Partition_Remote *	storage_partn;
    ServerT_Job_Ici *    				jobptr;
    ServerT_Disk_Operation				operation;
	ServerT_RSA_Type					rsa_type;
    int                                 blocksize;
    } ServerT_Remote_Storage_Ici;

/* This structure holds the calibration parameters used by the 	*/
/* server_calibrate process model								*/
typedef struct
	{
	int 				calibrate_model;
	double 				sampling_interval;
	double 				proportional_band;
	double				integral_constant;
	double				derivative_constant;
	double				error_threshold;
	double 				max_calibration_time;
	} ServerT_Calibration_Params;

/* This structure provides the information parsed by the server_mgr process to the spawned	*/
/* child processes																			*/
typedef struct
	{
	ServerT_Mode							server_compatibility_mode;
	char *									server_type_name_ptr;
	char * 									server_name;
	/* each CPU partition has its own paging system definition 	*/
	/* an array of size server_num_cpu_partitions				*/
	ServerT_Paging_System **				server_paging_system_pptr;
	int										server_blocksize;
	ServerT_Job **							server_jobs;
	int										server_num_jobs;
	ServerT_Disk_Interface **				server_interfaces;
	int										server_num_interfaces;
	ServerT_Disk_Table_Entry **				server_disks;
	int										server_num_disks;

	ServerT_Local_Storage *					server_local_storage_subsystems;
	ServerT_CPU_Partition_Description *		server_cpu_partition_info;
	int										server_num_cpu_partitions;
	ServerT_Storage_Partition_Description *	server_storage_partition_info;
	int										server_num_storage_partitions;

	ServerT_Calibration_Params *			server_calibrate_params;

	/* The process handles aren't really needed by the children, but this is a handy place	*/
	/* to keep the information																*/
	Prohandle								server_dispatch_process;
	Prohandle								server_cpu_process;
	Prohandle								server_disk_process;
	Prohandle								server_calibrate_process;
	} ServerT_Process_Info;



/* Use for various handles:																			*/
/*																									*/
/* ServerT_Job_Table_Handle		Contains the job table after it was obtained from the dispatcher	*/
/* ServerT_Job_Type_Handle		Refers to a specific job, pre-defined or dynamic. Also contains		*/
/*										an Server_Job_Table_Handle									*/	
/* ServerT_Job_Handle			Refers to a job instance. Also contains a Server_Job_Type_Handle	*/	

/* A complete description of the job processing system */
typedef ServerT_Job_Table* 		ServerT_Job_Table_Handle;

/* A self-contained job description */
typedef ServerT_Job_Type* 		ServerT_Job_Type_Handle;

/* All the information required to handle a single job instance */
typedef ServerT_Job_Instance* 	ServerT_Job_Handle;

/* Transfer data description for storage parition and individual disk */
typedef struct
	{
	int pbs; 		/* Actual physical block size to be transferred */
	int xfer_n; 	/* The number of physical blocks to be transferred */
	int l_xfer_s; 	/* The size of last physical block */
	} ServerT_Xfer_Data;

/* Storage partition related data for creating disk task operations */
typedef struct spar_op
	{
	int partn_i;									/* Partition index */
	ServerT_Disk_Raid raid_config;					/* RAID configuration */
	int raid_stripe_s;								/* RAID stripe size */
	ServerT_Storage_Partition_Disk_Info* disk_ptr; 	/* Descriptions of disks belonging to this 
													   storage partition */
	int disk_n;										/* Total number of disks belonging to this 
													   storage partition */
	} ServerT_Storage_Partition_Operation;

/* Disk task description from which the disk job ICI can be created */
typedef struct
	{
	int disk_i; 						/* Disk index in the disk entry table */
	int set_i;							/* The RAID0 set index, if applicable */
	ServerT_Disk_Operation disk_op; 	/* Disk operation to be performed */
	ServerT_Xfer_Data* disk_data_ptr; 	/* The description of data to be transferred in this disk */
	} ServerT_Disk_Task;

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _SERVER_DATA_H_INCL_ */
