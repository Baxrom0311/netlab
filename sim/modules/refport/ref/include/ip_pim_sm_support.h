/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_pim_sm_support.h (20950 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip_attribute_definer, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* ip_pim_sm_support.h	*/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*		 (A Delaware Corporation)		*/
/*	  7255 Woodmont Av., Suite 250  	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*		   All Rights Reserved.			*/
/****************************************/

#ifndef _IP_PIM_SIM_SUPPORT_H_INCL_
#define _IP_PIM_SIM_SUPPORT_H_INCL_

/****** Include Directives **********/
#include <opnet.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <oms_routing_convergence.h>
#include <ip_acl_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/**** Macros***/
#define	IPC_PIM_SPT_SWITCH_AFTER_FIRST_PKT		-1

#define IPC_PIM_DEFAULT_HOLDTIME_ATTR_VALUE		-2
#define IPC_PIM_INFINITE_HOLDTIME_ATTR_VALUE	-1
#define IPC_PIM_INFINITE_HOLDTIME				0xffff

#define IPC_PIM_ALL_INTERFACES					-1
#define IPC_PIM_COMPUTE_INTERFACE				-2

/****** Data Structures *************/
/* Definition of the enumerated data type for PIM-SM control message type	*/
typedef enum IpT_Pim_Sm_Msg_Type
	{
	IpC_Pim_Sm_Invalid_Msg			= -1,
	IpC_Pim_Sm_Hello_Msg			= 0,
	IpC_Pim_Sm_Register_Msg			= 1,
	IpC_Pim_Sm_Register_Stop_Msg	= 2,
	IpC_Pim_Sm_Join_Prune_Msg		= 3,
	IpC_Pim_Sm_Bootstrap_Msg		= 4,
	IpC_Pim_Sm_Assert_Msg			= 5,
	IpC_Pim_Sm_C_RP_Adv_Msg			= 8
	} IpT_Pim_Sm_Msg_Type;

/* Definition of the enumerated type for maintaining packet count */
typedef enum IpT_Pim_Sm_Pkt_Cnt_Status
	{
	IpC_Pim_Sm_Pkt_Cnt_Update_Reqd,
	IpC_Pim_Sm_Pkt_Cnt_Update_Done,
	IpC_Pim_Sm_Pkt_Cnt_Update_Not_Reqd
	} IpT_Pim_Sm_Pkt_Cnt_Status;

/* Definition of enumarated type for PIM support on interface.	*/
typedef enum IpT_Pim_Support
	{
	IpC_Pim_Disabled	= 0,
	IpC_Pim_Sm,
	IpC_Pim_Dm,
	IpC_Pim_Sm_Dm
	} IpT_Pim_Support;

/* Enumerated type to store a source of an RP information.	*/
typedef enum IpT_RP_Info_Source
	{
	IpC_RP_Info_Source_Invalid = 0,
	IpC_RP_Info_Source_Static,
	IpC_RP_Info_Source_Auto_RP,
	IpC_RP_Info_Source_Bootstrap,
	IpC_RP_Info_Source_Conf_Object
	} IpT_RP_Info_Source;
		
/* Definition of the data structure containing multicast	*/
/* route entry information									*/
typedef struct
	{
	Boolean				rpt_flag;				/* A flag, set to OPC_TRUE, if RP 		*/
												/* centered distribution tree is used	*/
												/* for this route						*/

	Boolean				spt_flag;				/* A flag, set to OPC_TRUE, if Shortest	*/
												/* Path tree w.r.t the source is used	*/
												/* for this route						*/

	IpT_Address			src_addr;				/* Address of the Source of the data	*/
												/* packet, or address of the Rendezvous	*/
												/* Point for the multicast group		*/

	IpT_Address			grp_addr;				/* Mutlicast group address				*/

	Boolean				wc_flag;				/* A flag, set to OPC_TRUE, if this 	*/
												/* route can be used for data packets	*/
												/* received from any source				*/

	int					in_intf;				/* This route entry is used only if 	*/
												/* data packets are received on this	*/
												/* IP interface							*/

    IpT_Address			in_intf_addr;			/* Also store the IP address of			*/
												/* upstream router/node corresponding	*/
												/* to the incoming interface			*/

	
	List*				out_intf_table_lptr;	/* The list of IP interfaces to which	*/
												/* the data packet needs to be forwarded*/

	List*				pkt_count_lptr;			/* List used to store information on	*/
												/* the number of packet received for	*/
												/* this group from a particular source.	*/
												/* Elements of type						*/
												/* IpT_Pim_Sm_Pkt_Count_Entry are stored*/
												/* in this list. Note that this list is	*/
												/* created only if there are receivers	*/
												/* for the group directly attached to	*/
												/* the router and atleast one packet is	*/
												/* received for	the group				*/

	Boolean				send_register_msgs;		/* This flag is associated with (S,G) 	*/
												/* entries and is used by the DR of a 	*/
												/* source to check if the DR has 		*/
												/* received register-stop for (S,G)		*/
												/* from the RP. This flag is set to		*/
												/* OPC_TRUE initially, until a register-*/
												/* stop msg sets it to OPC_FALSE		*/

	Boolean				send_reg_stop_msgs;		/* This flag is associated with (S,G)	*/
												/* entries and is used by the RP of a	*/
												/* group to check if register-stop msgs	*/
												/* should be sent when a register msg	*/
												/* encapsulate a data pkt from a source	*/
												/* that has a (S,G) entry with SPT bit	*/
												/* set. This flag will be cleared		*/
												/* periodically by a timer, to rate		*/
												/* limit the register-stops and to take	*/
												/* care of lost register-stops.			*/

	Evhandle			data_timeout_evhandle;	/* Event to remove a (S, G) state after	*/
												/* a user specified time period with no	*/
												/* activity.  Event will only be used	*/
												/* for (S, G) routes.					*/
	
	Evhandle			send_reg_stop_evhandle;	/* Handle to the event for resetting the*/
												/* send register stop message flag on	*/
												/* this route entry.					*/
	
	Evhandle			send_reg_evhandle;		/* Handle to the event for resetting the*/
												/* send register messages flag for this	*/
												/* route entry.							*/

	} IpT_Pim_Sm_Rte_Entry;

/* Definition of the data structure containing Neighbor information.	*/
/* This information is updated/created through receiving Hello messages	*/
typedef struct
	{
	IpT_Address		nbr_ip_addr;		/* Address of the neighbor intf.	*/
	
	int				intf_num;			/* IP Interface the neighbor is		*/
										/* heard from.						*/
	
	Boolean			dr_flag;			/* A flag, set to TRUE, if this		*/
										/* neighbor is the DR.				*/
	
	double			hold_time;			/* Hold time provided by the		*/
										/* neighbor in the Hello message.	*/
										/* This is the length of time		*/
										/* before this neighbor is timed	*/
										/* out.								*/
	
	double			last_update_time;	/* Last time a Hello message was	*/
										/* received from this neighbor.		*/
	} IpT_Pim_Sm_Nbr_Entry;

/* Definition of the data structure containing Designator Router (DR) information	*/
typedef struct
	{
	IpT_Address				dr_ip_addr;		/* Address of the DR			*/

	Boolean					i_am_dr_flag;	/* A flag, set to TRUE, if this	*/
											/* router is the DR.			*/
	
	IpT_Pim_Sm_Nbr_Entry*	nbr_entry_ptr;	/* The neighbor data structure	*/
											/* for the DR.  Will be NIL if	*/
											/* the i_am_dr_flag is set to	*/
											/* TRUE.						*/
	
	Evhandle				timeout_evhandle;	/* Event to timeout the		*/
												/* neighbor.  It will be	*/
												/* reset everytime a new	*/
												/* Hello message is received*/
												/* Will be an invalid event	*/
												/* if the i_am_dr_flag is	*/
												/* set to TRUE.				*/

	} IpT_Pim_Sm_Dr_Entry;

/* Definition of the data structure containing all timer related information.		*/
typedef struct
	{
	double			join_prune_period;	/* Specifies how often this node	*/
										/* will send Join/Prune messages to	*/
										/* multicast state entries active.	*/
	
	double			join_prune_holdtime;/* Specifies the holdtime that will	*/
										/* be placed in Join/Prune messages	*/
										/* It will be used by neighboring	*/
										/* nodes to timeout multicast		*/
										/* state entries received by the	*/
										/* advertising node.				*/
	
	double			data_timeout;		/* Specifies the time of inactivity	*/
										/* for a pariticular (S, G) state	*/
										/* before it is removed from the	*/
										/* multicast route table.			*/
	
	double			rpf_update_period;	/* Specifies the amount of time to	*/
										/* wait between updating the iif of	*/
										/* each multicast route entry.		*/
	
	Evhandle		join_prune_evhandle;/* Handle to the scheduled event for*/
										/* the peridoic sending of join/	*/
										/* prune messages.  This event will	*/
										/* be invalid if Sim Efficiency mode*/
										/* is enabled.						*/
	
	Evhandle		rpf_update_evhandle;/* Handle to the scheduled event for*/
										/* the periodic updating of the RPF	*/
										/* interfaces for all mcast routes.	*/
										/* This event will be invalid if	*/
										/* Sim Efficinecy mode is enabled.	*/
	
	Evhandle		data_rate_timer_evhandle;	/* Handle to the scheduled	*/
												/* event for the periodic	*/
												/* checking of whether the	*/
												/* routes in the mcast		*/
												/* route table should switch*/
												/* to shortest path.		*/
	} IpT_Pim_Sm_Timer_Info;

/* Definition of Hello message data structure	*/ 
typedef struct
	{
	int			option_type;			/* The type of the option given in	*/
										/* option_value field				*/
										
	int			option_len;				/* The length of the option in bytes*/

	double		option_value;			/* The value of the option			*/
	} IpT_Pim_Sm_Hello_Msg;

/* Definition of Register message data structure	*/
typedef struct
	{
	Boolean		border_bit;				/* Border bit						*/

	Boolean		null_bit;				/* Null register message bit		*/
	} IpT_Pim_Sm_Register_Msg;

/* Definition of Register stop message data structure	*/
typedef struct
	{
	IpT_Address		grp_addr;			/* Group address of which the 		*/
										/* Register-Stop is being sent		*/

	IpT_Address		src_addr;			/* The data sent by this source		*/
										/* should not be sent to the RP 	*/
										/* encapsulated in Register msgs	*/
	} IpT_Pim_Sm_Register_Stop_Msg;

/* Definition of Join/Prune message data structure	*/
typedef struct
	{
	IpT_Address		upstream_neighbor_addr;	/* Address of the Upstream neighbor	*/
											/* to which this message is sent	*/

	int				upstream_neighbor_intf;	/* Interface to reach the upstream	*/
											/* neighbor.						*/

	int				num_grps;				/* The number of multicast group	*/
											/* sets contained in this message	*/

	double			hold_time;				/* The amount of time a receiver	*/
											/* must keep the Join/Prune state	*/
											/* alive, in seconds				*/

	List*			join_prune_lptr;		/* The multicast group Join/Prune	*/
											/* information is stored in this	*/
											/* list. This list contains			*/
											/* IpT_Pim_Sm_Join_Prune_List_Elem	*/
											/* data structures					*/
	} IpT_Pim_Sm_Join_Prune_Msg;

/* Definition of PIM-SM message data structure. This data structure is used	*/
/* as a wrapper for PIM-SM message (Hello, Register and Join/Prune) data	*/
/* structures. This wrapper data structure is needed to print the contents	*/
/* of PIM-SM message data structures in ODB using pkprint					*/
typedef struct
	{
	IpT_Pim_Sm_Msg_Type		msg_type;		/* Type of the PIM-SM message	*/

	void*					msg_ds_ptr;		/* Pointer to the PIM-SM message*/
											/* data structure				*/
	} IpT_Pim_Sm_Msg;


/* Definition of the data structure containing Join/Prune	*/
/* information for a multicast group						*/
typedef struct
	{
	IpT_Address		grp_addr;				/* Multicast group address			*/

	int				num_join_src;			/* Number of join source addresses	*/

	int				num_prune_src;			/* Number of prune source addresses	*/

	List*			join_src_lptr;			/* List containing the Join source	*/
											/* addresses						*/

	List*			prune_src_lptr;			/* List containing the Prune source	*/
											/* addresses						*/
	} IpT_Pim_Sm_Join_Prune_List_Elem;

/* Definition of the data structure containing Join/Prune Source address information	*/
typedef struct
	{
	IpT_Address			src_addr;			/* Address of the RP or Source for	*/
											/* the IP group						*/

	Boolean				wc_bit;				/* Wild Card bit					*/

	Boolean				rpt_bit;			/* RP Tree bit						*/
	} IpT_Pim_Sm_Join_Prune_Src;

/* Definition of the data structure containing Rendezvous Point information	*/
typedef struct
	{
	IpT_Address				grp_addr;		/* Multicast group address			*/
	
	int						mask;			/* Group mask.						*/
	
	IpT_Acl_List*			acl_list_ptr;	/* Group filter.					*/

	IpT_Address				rp_addr;		/* Address of the Rendezvous Point	*/
											/* for this multicast group			*/
	
	IpT_RP_Info_Source		rp_source_proto;/* Protocol that found this RP.		*/
	
	OpT_Int8				overwrite;		/* Specified whether this entry		*/
											/* should overwrite RP info found by*/
											/* auto-RP or bootstrap protocols.	*/
											/* Used only for static entries.	*/
	
	
	OpT_Int8				priority;		/* Used for bootstrap protocol, 	*/
											/* RP priority.						*/
	
	} IpT_Pim_Sm_Rp_Info;


/* Definition of the data structure containing Rendezvous Point information	*/
typedef struct
	{
	IpT_Address				grp_addr;		/* Multicast group address			*/
		
	IpT_Address				rp_addr;		/* Address of the Rendezvous Point	*/
											/* for this multicast group			*/
	} IpT_Pim_Sm_Group_RP_Mapping;

/* Definition of the data structure containing information on the number of		*/
/* packets received from a source destined to a multicast group					*/
typedef struct
	{
	IpT_Address				src_addr;			/* The source address of the packet	*/

	OpT_Packet_Size			byte_count;			/* Number of bytes received			*/

	Boolean					spt_entry_exists;	/* A flag, which is set to OPC_TRUE	*/
												/* when (S, G) entry is created for	*/
												/* this source						*/

	} IpT_Pim_Sm_Pkt_Count_Entry;

/* Definition for IpT_Pim_Sm_Ip_Intf data structure	*/
typedef	int		IpT_Pim_Sm_Ip_Intf;

/* Definition of the data structure containing information about an IP interface	*/
/* stored in the out interface table of a multicast route entry						*/
typedef struct
	{
	IpT_Pim_Sm_Ip_Intf	out_intf;			/* The out IP interface					*/

	Boolean				local_entry;		/* A flag, set to OPC_TRUE, if there 	*/
											/* are members of the group directly	*/
											/* attached to this interface			*/

	Boolean				downstream_entry; 	/* A flag, set to OPC_TRUE, if there	*/
											/* are members of the group, that can	*/
											/* be reached through a downstream		*/
											/* router that is attached to this		*/
											/* interface					 		*/

	IpT_Address		out_intf_addr;			/* Address of the downstream	*/
											/* interface for this entry.	*/
	
	double			hold_time;				/* HOld time provided by the	*/
											/* downstream router.  This will*/
											/* be used to determine when a	*/
											/* downstream router's			*/
											/* subscription to the group	*/
											/* expires.						*/
	
	double			last_update_time;		/* Last time a periodic			*/
											/* Join/Prune message was		*/
											/* received from the downstream	*/
											/* router for this entry.		*/
	
	Evhandle		timeout_evhandle;		/* Event to time out this oif	*/
											/* from the outgoing intf list	*/
	} IpT_Pim_Sm_Out_Intf_Table_Entry;

/****** Macros *****************/
#define ip_pim_sm_dr_entry_get(_dr_array_pptr,_intf_num)		((IpT_Pim_Sm_Dr_Entry *) (_dr_array_pptr [_intf_num]))
#define ip_pim_sm_expire_time_get(_generic_ptr)					((double) (_generic_ptr->last_update_time + _generic_ptr->hold_time))

/****** Procedures *****************/
IpT_Pim_Sm_Rte_Entry*				ip_pim_sm_support_mcast_rte_entry_get (IpT_Address grp_addr, IpT_Address src_addr, IpT_Pim_Sm_Ip_Intf in_intf, List* route_table);

IpT_Address							ip_pim_sm_rp_addr_get (PrgT_String_Hash_Table*	rp_hash_table_ptr, List* rp_info_lptr, IpT_Address grp_addr, int hash_mask);

IpT_Pim_Sm_Rte_Entry*				ip_pim_sm_rte_entry_alloc (void);
void								ip_pim_sm_rte_entry_dealloc (IpT_Pim_Sm_Rte_Entry* rte_entry_ptr);

IpT_Pim_Sm_Dr_Entry*				ip_pim_sm_dr_entry_alloc (void);
void								ip_pim_sm_dr_entry_dealloc (IpT_Pim_Sm_Dr_Entry* dr_entry_ptr);

IpT_Pim_Sm_Nbr_Entry*				ip_pim_sm_nbr_entry_alloc (void);
void								ip_pim_sm_nbr_entry_dealloc (IpT_Pim_Sm_Nbr_Entry* nbr_entry_ptr);
IpT_Pim_Sm_Nbr_Entry*				ip_pim_sm_nbr_entry_get (List* nbr_lptr, IpT_Address nbr_ip_addr);

IpT_Pim_Sm_Join_Prune_List_Elem*	ip_pim_sm_join_prune_grp_create (IpT_Pim_Sm_Rte_Entry* rte_entry_ptr);
IpT_Pim_Sm_Join_Prune_Src*			ip_pim_sm_join_prune_src_create (IpT_Pim_Sm_Rte_Entry* rte_entry_ptr,
																	 IpT_Address src_addr,
																	 Boolean wc_flag,
																	 Boolean rpt_flag);
void								ip_pim_sm_join_prune_list_src_insert (IpT_Pim_Sm_Join_Prune_List_Elem* join_prune_lelem_ptr,
																		  IpT_Pim_Sm_Join_Prune_Src* join_prune_src_ptr,
																		  Boolean join_prune);
void								ip_pim_sm_join_prune_list_grp_insert (IpT_Pim_Sm_Join_Prune_Msg* join_prune_msg_ptr,
																		  IpT_Pim_Sm_Join_Prune_List_Elem* join_prune_lelem_ptr);

IpT_Pim_Sm_Hello_Msg*				ip_pim_sm_hello_msg_create (void);
IpT_Pim_Sm_Hello_Msg*				ip_pim_sm_hello_msg_copy (IpT_Pim_Sm_Hello_Msg* hello_msg_ptr);
void								ip_pim_sm_hello_msg_destroy (IpT_Pim_Sm_Hello_Msg* hello_msg_ptr);
void								ip_pim_sm_hello_msg_print (IpT_Pim_Sm_Hello_Msg* hello_msg_ptr, PrgT_List* output_lptr);

IpT_Pim_Sm_Register_Msg*			ip_pim_sm_register_msg_create (void);
IpT_Pim_Sm_Register_Msg*			ip_pim_sm_register_msg_copy (IpT_Pim_Sm_Register_Msg* reg_msg_ptr);
void								ip_pim_sm_register_msg_destroy (IpT_Pim_Sm_Register_Msg* reg_msg_ptr);
void								ip_pim_sm_register_msg_print (IpT_Pim_Sm_Register_Msg* reg_msg_ptr, PrgT_List* output_lptr);

IpT_Pim_Sm_Register_Stop_Msg*		ip_pim_sm_register_stop_msg_create (void);
IpT_Pim_Sm_Register_Stop_Msg*       ip_pim_sm_register_stop_msg_copy (IpT_Pim_Sm_Register_Stop_Msg* reg_stop_msg_ptr);
void								ip_pim_sm_register_stop_msg_destroy (IpT_Pim_Sm_Register_Stop_Msg* reg_stop_msg_ptr);
void								ip_pim_sm_register_stop_msg_print (IpT_Pim_Sm_Register_Stop_Msg* reg_stop_msg_ptr,
											PrgT_List* output_lptr);
IpT_Pim_Sm_Join_Prune_Msg*			ip_pim_sm_join_prune_msg_create (void);
IpT_Pim_Sm_Join_Prune_Msg*			ip_pim_sm_join_prune_msg_copy (IpT_Pim_Sm_Join_Prune_Msg* join_prune_msg_ptr);
void								ip_pim_sm_join_prune_msg_destroy (IpT_Pim_Sm_Join_Prune_Msg* joine_prune_msg_ptr);
void								ip_pim_sm_join_prune_msg_print (IpT_Pim_Sm_Join_Prune_Msg* join_prune_msg_ptr, PrgT_List* output_lptr);

IpT_Pim_Sm_Msg*						ip_pim_sm_msg_create (void);
IpT_Pim_Sm_Msg*						ip_pim_sm_msg_copy (IpT_Pim_Sm_Msg* msg_ptr);
void								ip_pim_sm_msg_destroy (IpT_Pim_Sm_Msg* msg_ptr);
void								ip_pim_sm_msg_print (void* msg_ptr, PrgT_List* output_lptr);

IpT_Pim_Sm_Join_Prune_List_Elem*	ip_pim_sm_join_prune_list_elem_alloc (void);
void								ip_pim_sm_join_prune_list_elem_dealloc (IpT_Pim_Sm_Join_Prune_List_Elem* join_prune_list_elem_ptr);

IpT_Pim_Sm_Join_Prune_Src*			ip_pim_sm_join_prune_src_alloc (void);
void								ip_pim_sm_join_prune_src_dealloc (IpT_Pim_Sm_Join_Prune_Src* join_prune_src_ptr);

IpT_Pim_Sm_Rp_Info*					ip_pim_sm_rp_info_alloc (void);
void								ip_pim_sm_rp_info_dealloc (IpT_Pim_Sm_Rp_Info* rp_info_ptr);
IpT_Pim_Sm_Rp_Info*					ip_pim_sm_rp_info_get (List* rp_info_lptr, IpT_Address grp_addr);

IpT_Pim_Sm_Out_Intf_Table_Entry*	ip_pim_sm_out_intf_table_entry_alloc (void);
void								ip_pim_sm_out_intf_table_entry_dealloc (IpT_Pim_Sm_Out_Intf_Table_Entry* out_intf_table_entry_ptr);

IpT_Pim_Sm_Pkt_Count_Entry*			ip_pim_sm_pkt_count_entry_alloc (void);
void								ip_pim_sm_pkt_count_entry_dealloc (IpT_Pim_Sm_Pkt_Count_Entry* pkt_count_entry_ptr);

void 	                            ip_pim_sm_rp_addr_validate (List* rp_info_table_lptr, Log_Handle loghndl);

void								ip_pim_sm_support_error (const char* msg1, const char* msg2, const char* msg3);

Boolean								ip_pim_sm_two_static_rps_compare (IpT_Address current_group_addr, IpT_Address current_group_mask, IpT_Address current_rp_addr,
											IpT_Address* best_group_addr_ptr, IpT_Address* best_group_mask_ptr, IpT_Address* best_rp_addr_ptr);

Boolean								ip_pim_sm_static_dynamic_compare (IpT_Address current_group_addr, IpT_Address current_group_mask, IpT_Address current_rp_addr,
											IpT_Address* best_group_addr_ptr, IpT_Address* best_group_mask_ptr, IpT_Address* best_rp_addr_ptr, Boolean* overwrite_flag_ptr);

Boolean								ip_pim_sm_two_auto_rps_compare (IpT_Address current_group_addr, IpT_Address current_group_mask, IpT_Address current_rp_addr,
											IpT_Address* best_group_addr_ptr, IpT_Address* best_group_mask_ptr, IpT_Address* best_rp_addr_ptr);

Boolean								ip_pim_sm_two_bootstrap_compare (IpT_Address current_group_addr, IpT_Address current_group_mask, IpT_Address current_rp_addr, int priority,
											IpT_Address* best_group_addr_ptr, IpT_Address* best_group_mask_ptr, IpT_Address* best_rp_addr_ptr, int* best_priority_ptr, 
											int hash_mask, IpT_Address grp_addr);

Boolean								ip_pim_sm_auto_bootstrap_compare (void);

OmsT_Convergence_Handle				ip_pim_sm_get_routing_convg_stat_handle (OmsT_Convergence_Handle* convg_handle_array,
																			 IpT_Address mcast_group_address,
																			 Objid node_objid);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
