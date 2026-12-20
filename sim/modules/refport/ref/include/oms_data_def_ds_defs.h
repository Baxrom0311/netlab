/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_data_def_ds_defs.h (15124 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_data_def_ds_defs.h          */
/* Additional definitions file for */
/* Opnet Model Support package     */
/* Data Def sub-package            */

/****************************************/
/*      Copyright (c) 1986-2008       */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*        All Rights Reserved.          */
/****************************************/

#ifndef _OMS_DATA_DS_DEF_H_
#define _OMS_DATA_DS_DEF_H_

#include	"ip_addr_v4.h"
#include	"oms_dist_support.h"
#include    <oms_ext_file_support.h> 

#if defined (__cplusplus)
extern "C" {
#endif

/** This file defines the underlying data structures of the various **/
/** data types stored in the network-wide attribute database, which **/
/** is managed by the oms_data_def package.                         **/

/* ------------------- ACE Tier Information ----------------------- */

typedef struct
	{
	char*		tier_name;		/* ACE tier name.					*/
	int			listening_port;	/* Port using which this tier		*/
								/* spawns passive conenctions.		*/
	} GnaT_Ace_Tier_Info;


/* ---------------- Bgutil Traffic Configuration ------------------ */

/* Data structure that contains information obtained by parsing		*/
/* "Bgutil Traffic Configuration" special object.					*/

/* Enumerated type used for PDF fields of the data structure.		*/ 
typedef enum
	{
	OmsC_Bgutil_Constant,
	OmsC_Bgutil_Exponential,
	OmsC_Bgutil_Pareto,
	OmsC_Bgutil_Uniform,
	OmsC_Bgutil_Normal,
	OmsC_Bgutil_Unknown
	} OmsT_Bgutil_Pdf;


/* Used for storing user defined congestion area metrics. */
typedef struct
	{
	double      utilization;
    int         num_flows;
	} OmsT_Bgutil_Congestion_Area_Metrics;

/* Used for storing user defined congestion area definition criteria. */
typedef struct
	{
	OmsT_Bgutil_Congestion_Area_Metrics* metrics_ptr;
	
	Boolean                       match_all;
	double                        report_time_bucket;             
	} OmsT_Bgutil_Congestion_Area_Def;


typedef struct
	{
	int			long_duration;	/* Minimum duration of intervals in	*/
								/* units of mean packet arrivals	*/
								/* for which analytical approach is	*/
								/* also used.						*/
	int			micro_duration;	/* Minimum part of intervals for	*/
								/* which micro-simulation approach	*/
								/* is used for bgutil computations.	*/
	char		pk_pdf_name[32];/* Name of the PDF used in bgutil	*/
								/* packet size computing.			*/
	double		pk_min;			/* Minimum size of a bgutil packet.	*/
	double		pk_variance;	/* Variance of bgutil packet sizes.	*/
	char        ia_pdf_name[32];/* Name of the PDF used in bgutil   */ 
								/* packet interarrival time 		*/
								/* computing. 						*/
	double      ia_variance;    /* Variance of bgutil packet		*/
								/* interarrival times.				*/
	double      ia_min;         /* Minimum bgutil packet			*/
								/* interarrival time.				*/
	OmsT_Bgutil_Pdf	  pk_pdf;	/* PDF used for bgutil packet sizes.*/
	OmsT_Bgutil_Pdf	  ia_pdf; 	/* PDF used for bgutil packet		*/     
								/* interarrival times.				*/
	double	ia_var_over_mean_sq;/* Variance over square of mean		*/
	double	pk_var_over_mean_sq;/* ratios for packet size and		*/
								/* interarrival times to compute	*/
								/* variance quickly for a given		*/
								/* mean.							*/

	/* Following variables are used by OMS_QM package to detect		*/
	/* queue size convergence in a queuing system. Values specified	*/
	/* will determine the tolerance of their changes in mean and 	*/
	/* standard deviation. Higher values will yield less accurate	*/
	/* results than lower values, with a trade-off for speed.		*/
   
	int cnvg_intvl_incr_limit;  /* max number of allowed intervals  */
		                        /* before forcing convergence.      */ 

	double	mean_tolerance;		/* tolerance range for mean q_size  */
	double  std_dev_tolerance;	/* tolerance range for std.deviation*/
								/* of queue sizes.					*/
	Boolean do_scaling; /* toggle scaling on bottleneck for bgutil  */
    Boolean flow_mixing_enabled; /* Switch for enabling bgutil flow */
                                 /* mixing on links and CPU's.      */
	Boolean ip_flow_mixing_enabled;  /* Switch for enabling bgutil flow */
                                     /* mixing on IP intefaces.         */
	Boolean atm_flow_mixing_enabled; /* Switch for enabling bgutil flow */
                                     /* mixing on ATM switches.         */

	/* Attributes used for congestion areas analysis. */
    Boolean                             congestion_areas_enabled;  
	OmsT_Bgutil_Congestion_Area_Def*    congestion_area_def_ptr;
    OmsT_Ext_File_Handle	            congestion_area_file_hndl;
	
	} OmsT_Bgutil_Traf_Config_Info;


/* Struct used for storing link static background */
/* load information in a global database.         */       
typedef struct
	{
	int			                        delay_layer_info;	
	struct OmsT_Bgutil_Static_State*    bgutil_static_state_ptr;
	} OmsT_Bgutil_Static_State_Info;


/* -------------------- DOCSIS Profile Information -----------------*/

/*	The following datastructure is used for storing the information	*/
/*	DOCSIS Payload Header Suppression profiles						*/
typedef struct
	{
	char*			profile_name;          /* profile name          */
	double	        header_suppress_size;  /* packet size (in bits) */
	                                       /* to be suppressed      */
	}DocsisT_PHS_Profile_Info;


/*	The following datastructure is used for storing the information	*/
/*	about DOCSIS Upstream Physical profiles   						*/
typedef struct
	{
	char*			profile_name;          /* profile name           */
	char*			ch_modulation;         /* modulation scheme used */
	double 			ch_data_rate; 		   /* channel data rate 	 */	
	double 			ch_channel_width; 	   /* channel width			 */	
	double 			ch_center_frequency;   /* channel cenetr Freq.	 */
	int				ch_bytes_per_minislot; /* Bytes per minislot	 */ 
	double 			ch_ucd_interarrival_time;/* time between subsequent UCDs */
	Boolean			ch_conc_support;		/* indicates whether concatenation is enabled */
	Boolean			ch_frag_support;		/* indicates whether fragmentation  is enabled */
	int 			ch_min_frag_size;		/* min. fragment size in bytes */	

	} DocsisT_Upstrm_Phy_Profile_Info;


/*	The following datastructure is used for storing the information	*/
/*	about DOCSIS MAP profiles   						*/
typedef struct
	{
	char*			profile_name; 
	Boolean			ch_map_constant_time_used;
	double			ch_map_constant_time;
	double			ch_usg_grant_interval;
	int 			ch_data_backoff_start;
	int 			ch_data_backoff_end;
	int				ch_num_contention_slots;
	int				ch_init_region;
	double			ch_stn_period;
	int				ch_short_grant_limit;
	int 			ch_payload_limit;
	} DocsisT_MAP_Profile_Info;


/*	The following datastructure is used for storing the information	*/
/*	about DOCSIS Physical Media Overhead Profiles					*/
typedef struct
	{
	char*			profile_name; 
	int				preamble;
	int 			FEC_parity;
	int 			FEC_codeword;
	int				guard_time;
	int				last_cdwrd_shorten;
	} DocsisT_PMD_Ohd_Profile_Info;


/*	The following datastructure is used for storing the information	*/
/*	about DOCSIS Modulation profiles		   						*/
typedef struct
	{
	char*							profile_name; 
 	DocsisT_PMD_Ohd_Profile_Info*	req_frames_ohd;
 	DocsisT_PMD_Ohd_Profile_Info*	req_data_frames_ohd;
 	DocsisT_PMD_Ohd_Profile_Info*	short_data_frames_ohd;
 	DocsisT_PMD_Ohd_Profile_Info*	long_data_frames_ohd;
	} DocsisT_Modulation_Profile_Info;	


/*	The following datastructure is used for storing the information	*/
/*	about DOCSIS Downstream Channel profiles   						*/
typedef struct
	{
	char*			profile_name;          		/* profile name          */
	double 			dnstrm_data_rate; 		    /* channel data rate 	 */	
	double 			dnstrm_channel_width; 	    /* channel width		 */	
	double 			dnstrm_center_frequency;    /* channel cenetr Freq.	 */
	double 			dnstrm_interlv_delay;   	/* channel cenetr Freq.	 */

	} DocsisT_Dnstrm_Ch_Profile_Info;

/* -------------------- IP Ping Information ----------------------- */

/* Data Structure to define an ICMP Echo Messasge (i.e., Ping) pattern.	*/
/* Each node using "ping" can specify a patten defined on the special	*/
/* object for IP layer -- IP Attribute Definer.							*/
typedef struct
	{
	char*		name;			/* Name of the ping pattern.		*/
	double		interval;		/* Time between successive "ping"	*/
								/* packet transmissions.			*/
	int			pkt_size;		/* Packet size (bytes) to be sent	*/
								/* to the specified host.			*/
	int			count;			/* Number of "ping" packets (ICMP	*/
								/* ECHO Requests) to be sent.		*/
	double		timeout;		/* Time after which the sent ping	*/
								/* requests is considered lost.		*/
	Boolean		record_route;	/* Determines if the path that the	*/
								/* ping packet traverses needs to	*/
								/* be recorded in the IP packet.	*/
	InetT_Addr_Family	version;/* Whether IPv4 or IPv6 should be	*/
								/* used.							*/
	} IpT_Icmp_Ping_Pattern;


/* --------------------- IP Compression Info ----------------------- */

/* Enumarated type to define various compression methods implemented */
/* in the IP model suite.                                            */
typedef enum
	{
	IpC_No_Compression,          /* No compression is used.                   */
	IpC_TCPIP_Header_Comp,       /* TCP/IP Header compression: RFC 1144.      */ 
	IpC_Per_Interface_Comp,      /* Per Interface (entire packet) compression.*/
	IpC_Per_Virtual_Circuit_Comp /* Per VC (payload) compression.             */
	} IpT_Compression_Method;

/* The data structure IpT_Compression_Info is used to store          */
/* information about different data compression schemes deployed in  */
/* IP routers. Each IP interface of a router can use a different     */
/* compression scheme. The details of these schemes are defined      */
/* under the IP Compression Info attribute of the IP Special Object  */
/* node. Each compression scheme is identified by its unique name.   */ 
typedef struct
    {
    char*     		   name;		 /* Name of the compression scheme.*/
    IpT_Compression_Method method;		 /* Compression method used.	   */
	Distribution*      comp_ratio_dist_ptr;  /* PDF pointer for comp ratio.    */
    double    		   compression_delay;    /* Compression delay per bit.     */
    double                 decompression_delay;  /* Decompression delay per bit.   */
    } IpT_Compression_Info;


/* ------------ Multi-tier Application Parameters -------------	*/

/* Enumerated constants for the operation type for a particular	*/
/* row entry of the entire profile 								*/
typedef enum
    {
    Multi_Tier_Processing,
    Multi_Tier_Data_Transfer
    } GnaT_Multi_Tier_Operation;

/* The transaction record corresponds to a single row of the profile. All the information is from the       */
/* special object and stored into the database by the scripted_app_parser. The transaction profile is stored*/
/* as a dynamic array and each row corresponds to this transaction record                                   */
typedef struct
	{
	char*               source_address;             /* The source in the next transaction record entry      */
	char*               destination_address;        /* The destination in the next transaction record entry */
	GnaT_Multi_Tier_Operation operation_type;       /* Whether packet tranfer or server processing          */
	double*             request_gen_delay_array;    /* Pointer to the request generation delay values taken */
													/* from the actual request time values measured by MVI.*/
	OmsT_Dist_Handle	request_gen_delay_dist_handle; /* The Distibution contains all the information related */
													/* to the request time delay and the type of distribution*/
	double*             response_gen_delay_array;   /* Pointer to the response generation delay values taken*/
													/* from the actual response time values measured by MVI.*/
	OmsT_Dist_Handle	response_gen_delay_dist_handle;/* The Distibution contains all the information related */
													/* to the response time delay and the type of distribution */
	double*             res_data_size_array;        /* Pointer to the response data size values taken from  */
													/* actual request time values measured by MVI.          */
	OmsT_Dist_Handle	res_data_size_dist_handle;     /* The Distibution contains all the information related */
													/* to the response data size and the type of distribution*/
	double*             req_data_size_array;        /* Pointer to the request transfer size values taken    */
													/* from the actual request transfer size values measured*/
													/* by MVI.                                              */
	OmsT_Dist_Handle	req_data_size_dist_handle;     /* The Distibution contains all the information related */
													/* to the request data size and the type of distribution*/
	OmsT_Dist_Handle	transfer_count_dist_handle;    /* The Distibution contains all the information related */
													/* to the transfer count and the type of distribution   */
	} GnaT_Multi_Tier_Trans_Rec;


/* The structure is being stored atomically into the database on the profile name or 'name'         */
/* To prevent other nodes in the subsequent source-dest pairs of the profile from accessing the     */
/* profile the pointer to the profile is passed                                                     */
typedef struct
    {
    char*       name;               /* The unique index which segregates the different transaction   */
                                    /* profiles and access the transaction profile from the special  */
                                    /* object database                                               */
    int         num_entries;        /* Number of source-destination paths in the transaction profile */
    GnaT_Multi_Tier_Trans_Rec*    transaction_record_ptr;
                                    /* The transaction information like the source-destination pair  */
                                    /* and the delay encountered at each one of them is kept here    */
    } GnaT_Multi_Tier_Trans_Profile;


/* --------------------- Encoder Parameters ----------------------- */

/* The data structure GnaC_Voice_Encoder_Params is used to strore 	*/
/* encoder specific parameters. When a node originates a voice call */
/* it derives its encoder parameters from the special object. The 	*/
/* caller specifies the encoder type used by the destination node.	*/
typedef struct
	{
	char*			name;					/* Name of the encoding scheme */
	double			frame_size;				/* Length in time of each voice frame */
	double			lookahead_size;			/* Extra time for prediction data */
	double			dsp_proc_ratio;			/* Time taken for analyzig data	*/
	double 			speech_rate;            /* Reduced bit-rate while speaking */
	double			silence_rate;			/* Reduced bit-rate while silent */
	} GnaT_Voice_Encoder_Params;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* !defined _OMS_DATA_DS_DEF_H_ */
