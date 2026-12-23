/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/smart_mac_support.h (4272 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of wireless/smac/smart_mac_config.pr.c.
 */
/** File that defines data structures and constants	**/
/** for Smart MAC model.							**/

/*****************************************************/
/*           Copyright (c) 2005-2008                 */  
/*          by OPNET Technology, Inc.                */  
/*            (A Delaware Corporation)               */  
/*        7255 Woodmont Av., Suite 250               */  
/*     Bethesda, MD 20814, U.S.A.     				 */
/*              All Rights Reserved.                 */  
/*****************************************************/

/* Protect against multiple includes.   	*/
#ifndef _SMART_MAC_SUPPORT_H_INCLUDED_
#define _SMART_MAC_SUPPORT_H_INCLUDED_

/****** Include files ******/
#include <opnet.h>
#include "ip_addr_v4.h"
#include "ip_rte_support.h"

/* Macros.	*/

#if defined (__cplusplus)
extern "C" {
#endif

#define	SMACC_NODE_FIX	0
#define	SMACC_NODE_MOB	1

#define SMACC_BITMAP_SEG_SIZE	64

/********* Data structure definition. *******/

/* Defining the data structures for the 	*/
/* contention domain members.				*/

/* Initial position of the node containing	*/
/* the Smac module.							*/
/* For initialization purposes (saves time).*/
typedef struct SmacT_Contention_Member_Pos
	{
	double		x;
	double		y;
	double		z;
	double		lat;
	double		lon;
	double		alt;
	} SmacT_Contention_Member_Pos;

/* Information of a member of a contention	*/
/* domain.									*/
typedef struct SmacT_Contention_Member_Info
	{
	Objid							node_objid;	
	Objid							mac_addr_objid;
	Boolean							active_flag;
	Boolean							active_hidden_node_flag;	
	double							tx_range;
	double							tx_range_sqr;
	double							position_change_threshold;
	double							position_change_threshold_sqr;	
	double							last_position_update_time;
	double							tx_start_time_stamp;
	double							last_tx_end_time_stamp;	
	double							outgoing_rate;
	double							retx_avg;
	int								index;	
	SmacT_Contention_Member_Pos		pos;
	OpT_uInt64* 					reachabilty_bitmap_ptr;	
	char							node_name_str [256];
	} SmacT_Contention_Member_Info;

/* Contention table entries.				*/
typedef struct SmacT_Contention_Tbl_Entry
	{
	int	 			number_of_nodes;  			
	double		 	tx_data_rate_bps;			/* Throughput specified by user. */
	double			unicast_drop_probability;			
	double			broadcast_drop_probability;
	double			retransmission_avg;
	} SmacT_Contention_Tbl_Entry;

/* Contention table configuration.			*/
typedef struct SmacT_Contention_Table_Info
	{
	SmacT_Contention_Tbl_Entry*		contention_entry_array;
	int								total_rows;
	} SmacT_Contention_Table_Info;

/* Represents a list of contenders.			*/
typedef struct SmacT_Contention_Set_Info
	{
 	SmacT_Contention_Member_Info** 	members_array_ptr;	
	int								nodes_count;
	} SmacT_Contention_Set_Info;

/* Information about the reachability		*/
/* bitmap configuration. Used to access and	*/
/* maintain the reachability bitmaps at 	*/
/* every SMAC module.						*/
typedef struct SmacT_Reachability_Bitmap_Info
	{
	int			bitmap_segments_count;
	int			last_fix_nodes_segment_index;					
	OpT_uInt64	last_fix_nodes_segment_mask;
	}SmacT_Reachability_Bitmap_Info;

/* Contention Domain information.			*/
typedef struct SmacT_Contention_Domain_Info
	{
	SmacT_Contention_Set_Info*		fix_set_ptr;
	SmacT_Contention_Set_Info*		mobile_set_ptr;
	int								total_nodes;
	SmacT_Reachability_Bitmap_Info	bitmap_info;
	int								avg_num_contenders;
	SmacT_Contention_Table_Info*	contention_table_ptr;
	double							last_any_node_position_update_time;
	double							reach_update_time;
	double							pos_change_threshold;
	Boolean							hidden_node_check_flag;
	int								phy_overhead;
	int								ack_overhead;
	int								max_retransmission_count;
	double							phy_chnl_data_rate;
	} SmacT_Contention_Domain_Info;

/* Set of contention members defined 		*/
/* locally for every Smac module.			*/
typedef struct SmacT_Local_Contention_Members_Set
	{
	SmacT_Contention_Member_Info*	contender_ptr;	
	Boolean							in_range;
	int								next_rx_index;
	} SmacT_Local_Contention_Members_Set;


/* Function prototypes.						*/
int	smac_list_elem_add_comp (const void* list_elem_ptr1,  const void* list_elem_ptr2);


#if defined (__cplusplus)
}
#endif
/* Endif for protection against multiple includes. */
#endif /* _SMART_MAC_SUPPORT_H_INCLUDED_ */
