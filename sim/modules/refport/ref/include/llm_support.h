/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/llm_support.h (8164 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* llm_support.h 					*/
/* Lan Level Model Support package	*/

/****************************************/
/*   	Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _llm_support_h_
#define _llm_support_h_

#include <prg_string_hash_funcs.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS -------	*/

/* Total number of supported LAN types. These	*/
/* correspond to the different LAN types		*/
/* defined for the LlmT_Lan_Type enum below.	*/
#define	LlmC_Supported_Lan_Count	6

/*	Constants for different LAN types.	*/
typedef enum 
	{
	LlmC_Lan_Type_Unspec = -1,
	LlmC_10BaseT = 0,
	LlmC_100BaseT,
	LlmC_1000BaseX,
	LlmC_FDDI,
	LlmC_Token_Ring_4Mbps,
	LlmC_Token_Ring_16Mbps
	} LlmT_Lan_Type; 

/* Define the codes related to MAC's 		*/
/* operational mode and hub connectivity.	*/
typedef enum
	{
	LlmC_Lan_Technology_Unspec = -1,
	LlmC_Shared_Lan,
	LlmC_Switched_Lan
	} LlmT_Lan_Technology;
		
/* Define the codes that denote whether a		*/
/* devide is "physically" internal or external	*/
/* to the OPNET node.							*/
typedef enum
	{
	LlmC_Lan_Int_Member,
	LlmC_Lan_Ext_Member
	} LlmT_Lan_Dev_Type;

/*	Define macros for TCP and Ethernet packet sizes.*/
#define	LlmT_Tcp_Eth_Lan_Mss_Size	11680.0
#define	LlmT_Ethernet_Seg_Size		11208.0
#define	TIME_SLICE					512 / 10000000.0

#define	LlmC_Unspec_Wkstn_Id		-1
#define	LOAD_INT					0.25

/*	Define Macro for debug/trace.					*/
#define	LLM_LAN_TABLE_PRINT			op_prg_odb_ltrace_active ("lan_table")

/* ---- (SECTION_DT) DATA TYPES ---- */

typedef int LlmT_Cont_Mac_Count;

/*	Data structure for internal or external member	*/
/*	 connected to the LAN via a LAN link.			*/
typedef struct
	{
	LlmT_Lan_Dev_Type   device_type;    /*  Device type: Internal or External members.		  */
	int                 device_id;      /*  Device (wkstn, server or router etc.) identifier.   */
	int                 instrm;         /*  In-stream identifier through which an external      */
										/*  device is connected to the LAN.                     */
	int                 outstrm;        /*  Out-stream identifier through which an external     */
										/*  member can be reached from the LAN node.            */
	OpT_Int64           mac_addr;       /*  External member Ethernet address.                   */
	} LlmT_Lan_Dev_Record;

/*	Data structure for storing information for 		*/
/*	each LAN.										*/
typedef struct
	{
	char						lan_node_name [128];/*	name for a given LAN node.		*/
	LlmT_Lan_Dev_Record**		device_list_ptr;	/*	List conatining data structures	*/
													/*	for internal and external		*/
													/*	members of the LAN node.		*/
	int							device_list_size;

	PrgT_String_Hash_Table*		trans_conn_table_ptr;	/* Maintains records used to associate	*/
													    /* traffic to transport connections.	*/
		
	int							last_assigned_wkstn_id;
	Distribution*				int_mem_dist_ptr;	/*	Distribution used to generate a	*/
													/*	workstation ID from the total	*/
													/*	number of workstatiojns.		*/
	LlmT_Lan_Type				lan_type;			/*	Data Link Layer protocol type	*/
													/*	for the given LAN node.			*/
	double						lan_speed;			
	LlmT_Lan_Technology			lan_mac_technology;	/*	Operation mode for Ethernet.	*/
													/*	Half-Duplex or Full-Duplex.		*/
	} LlmT_Lan_Desc;


typedef LlmT_Lan_Desc*		LlmT_Lan_Handle;


/*	Data structure for storing information for each	*/
/*	active transport connection in a LAN node.		*/
typedef struct
	{
	int							wkstn_id;
	int							trans_rem_port;
	int							trans_local_port;
	} LlmT_Trans_Connection_Table_Elem;

/*	Data structure for storing information for each	*/
/*	LAN node in the network.						*/
typedef struct
	{
	LlmT_Lan_Handle         lan_handle;           
	Objid                   lan_node_objid;
	} LlmT_Lan_Handle_Table_Elem;

/* Shared LAN mode performance data -- for each value	*/
/* possible w.r.t. the load granularity, there is a		*/
/* element of the following data structure type at each	*/
/* shared LAN node in the network.						*/
typedef struct
	{
	/* Load for which the following elements in	*/
	/* the data structure correspond to.		*/
	double			load;

	/* Service time (and corresponding variance) that	*/
	/* packet processing in the shared media incurrs.	*/
	double			service_time;
	double			service_time_variance;

	/* The packet loss ratio (e.g., in ethernet	*/
	/* bases LANs) to discard packets.			*/
	double			pkt_loss_ratio;

	/* Distribution used to determine service times	*/
	/* for individual packets. This is loaded based	*/
	/* the values read from performance tables, and	*/
	/* distribution based on the LAN type.			*/
	Distribution*	service_time_distptr;
	} LlmT_Lan_Perf_Data_Record;

/* Define a table to hold all the above records.	*/
typedef struct
	{
	int							station_count;
	double						load_gran;
	LlmT_Lan_Perf_Data_Record*	perf_rec_ptr;
	} LlmT_Lan_Perf_Data;

/* Since the above performance tables are built using	*/
/* a single packet size value, we need an adjustment	*/
/* table to approximately correct the contention delay	*/
/* and packet loss ratio values for different packets.	*/
typedef struct
	{
	int				packet_size;
	double			cont_delay_adj;
	double			packet_loss_adj;
	} LlmT_Lan_Perf_Adj_Table;

/* Currently there are 56 possible entries in this	*/
/* adjustment table (from 1000 bits to 12000 bits	*/
/* in steps of 200 bits.)							*/
#define LlmC_Perf_Adj_Table_Entry_Count		56

typedef struct
	{
	int						total_entries;
	Boolean					perf_rec_read;
	LlmT_Lan_Type			lan_type;
	LlmT_Lan_Perf_Data*		perf_data_ptr;
	} LlmT_Lan_Perf_Dbase;
									  

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */
LlmT_Lan_Handle		llm_lan_handle_get (Objid lan_objid);
void				llm_random_wkstn_id_assign (LlmT_Lan_Handle lan_node_handle, int* wkstn_id_ptr);
Compcode			llm_trans_new_session (LlmT_Lan_Handle lan_handle, int* wkstn_id_ptr, int remote_port, 
						int loc_port);
Compcode			llm_lan_handle_update (LlmT_Lan_Handle lan_node_handle, int int_dev_count, int ext_dev_count,
						LlmT_Lan_Type lan_node_type, LlmT_Lan_Technology operation_mode, int in_strm, 
						int out_strm, OpT_Int64 mac_address);
double				llm_tx_delay_compute (LlmT_Lan_Handle lan_handle, double pksize);
LlmT_Trans_Connection_Table_Elem*	llm_trans_conn_record_get (LlmT_Lan_Handle lan_handle, int local_port, int remote_port);
void				llm_trans_conn_record_free (LlmT_Lan_Handle lan_handle, int wkstn_id, 
						int remote_port, int local_port);
void				llm_lan_table_print ();
void				llm_device_info_print (LlmT_Lan_Handle lan_handle);
void				llm_error (const char* msg1, const char* msg2, const char* msg3);
void				llm_trans_conn_table_print (LlmT_Lan_Handle lan_handle);

void				llm_lan_performance_table_build (LlmT_Lan_Type lan_type, int num_stations,
						double* granularity_ptr, int* max_lan_perf_table_index_ptr,
						LlmT_Lan_Perf_Data_Record** shared_llm_perf_data_pptr);
void				llm_lan_perf_data_fill (LlmT_Lan_Perf_Dbase* lan_dbase_ptr, int num_stations, 
						double** granularity_pptr, int** max_lan_perf_table_index_pptr,
						LlmT_Lan_Perf_Data_Record** shared_llm_perf_data_pptr);
Distribution*		llm_support_dist_load (LlmT_Lan_Type lan_type, double service_time, 
						double service_time_variance);
LlmT_Lan_Perf_Adj_Table* llm_lan_performance_adjustment_table_build (LlmT_Lan_Type lan_type);

void				llm_lan_perf_table_create (LlmT_Lan_Perf_Dbase* lan_dbase_ptr); 
void				llm_lan_perf_table_print (LlmT_Lan_Perf_Dbase* lan_dbase_ptr);
void				llm_lan_station_index_find (LlmT_Lan_Perf_Dbase* lan_dbase_ptr, int num_stations, 
						int* low_index_ptr, int* high_index_ptr);
int					llm_perf_station_count_comp_proc (const void*, const void*);

void				llm_mac_invalid_conn_dev_log_write (char* neighbor_node_name, char* myname);
void				llm_mac_hub_conn_log_write ();

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* _llm_support_h_ */
