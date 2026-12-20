/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_igmp_support.h (9260 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* ip_igmp_support.h */

/****************************************/
/* 	   Copyright (c) 1987-2008        */
/*		by OPNET Technologies, Inc.		*/
/*	    (A Delaware Corporation)	    */
/*	 7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*	      All Rights Reserved.	        */
/****************************************/

/* IP - provided support for minor port." bgp_support.ex.c     */

#ifndef _IP_IGMP_SUPPORT_H_INCL_
#define _IP_IGMP_SUPPORT_H_INCL_

/****** Include Directives **********/
#include <ip_addr_v4.h>

#if defined (__cplusplus)
extern "C" {
#endif

/****** Data Structures *************/
/* If attribute set to "Auto-Calculate", it will have the following value	*/
#define	IP_IGMP_ATTR_SET_TO_AUTO_CALC		-1

/* If an attribute is set to "Same as Router-Wide Setting", it will have value -2.	*/
#define	IP_IGMP_TIMER_SET_AS_ROUTER_SETS	-2

/* Macro used to inform PIM-SM that the multicast group was configured as "static".	*/ 
#define IPC_IGMP_LOCAL_GROUP_IFACE   -5

/* Definition of the enumerated data type to identify the type of	*/
/* an IGMP message.											     	*/
typedef enum IpT_Igmp_Msg_Type
	{
	IpC_Igmp_Membership_Query_Msg = 17,
	IpC_Igmp_Membership_Report_Msg = 22,
	IpC_Igmp_Leave_Group_Msg = 23
	} IpT_Igmp_Msg_Type;

/* Definition of the enumerated data type to identify the type of	*/
/* notification sent to the PIM-SM process							*/
typedef enum IpT_Igmp_Rte_Pim_Sm_Notify_Type
	{
	IpC_Igmp_Rte_Pim_Sm_Notify_Plus		= 0,
	IpC_Igmp_Rte_Pim_Sm_Notify_Minus	= 1
	} IpT_Igmp_Rte_Pim_Sm_Notify_Type;

/* Definition of the enumerated data type to identify the type of	*/
/* information contain in the parent-to-child memory between IP and	*/
/* IGMP Host processes												*/
typedef enum IpT_Igmp_Host_Ptc_Type
	{
	IpC_Igmp_Host_Other     = -1,	/* An IGMP message is received						*/
	IpC_Igmp_Host_Join_Req  = 0,	/* A Join request is received from an application	*/
	IpC_Igmp_Host_Leave_Req = 1		/* A Leave request is received from an application	*/
	} IpT_Igmp_Host_Ptc_Type;

/* Definition of the data structure used as Argument memory	*/
/* when IGMP process invokes PIM-SM process. IGMP process	*/
/* invokes PIM-SM to notify it of a host on the local LAN	*/
/* has joined/left an IP group								*/
typedef struct
	{
	IpT_Igmp_Rte_Pim_Sm_Notify_Type		type;		/* The type of the notification		*/

	IpT_Address							grp_addr;	/* The IP group address a host on	*/
													/* the local LAN has joined/left	*/		

	int									intf_num;	/* The IP interface to which the	*/
													/* local LAN is attached			*/
	} IpT_Igmp_Rte_Pim_Sm_Arg_Mem;

/* Definition of the data structure containing IGMP attributes.	*/
/* At time zero, the IGMP Host and Router attributes are read	*/
/* into this data structure and a pointer to the data structure	*/
/* is stored in the module memory. This data structure is		*/
/* accessed by all the three IGMP process models through the	*/
/* module memory												*/
typedef struct
	{
	int        	robustness_variable;        /* IGMP Robustness Variable attribute         */
	int     	query_interval;             /* IGMP Query Interval attribute              */ 
	int     	query_response_interval;    /* IGMP Query Response Interval attribute     */ 
	int     	startup_query_interval;     /* IGMP Startup Query Interval attribute      */
	int        	startup_query_count;        /* IGMP Startup Query Count attribute         */
	int        	last_member_query_count;    /* IGMP Last Member Query Count attribute     */
	double     	last_member_query_interval; /* IGMP Last Member Query Interval attribute  */
	int			querier_timeout;			/* A router assumes there is no other querier */ 
											/* present after this timeout, Querier Timeout*/
											/* attribute. 								  */
	int			grp_member_interval;		/* A router assumes there are no other members*/
											/* for a group, Group Membership Interval 	  */
											/* attribute.								  */
	Boolean    igmp_sim_efficiency;		    /* IGMP Simulation efficiency mode			  */
	List*	   static_groups_lptr;			/* List of statically configured groups.	  */
	} IpT_Igmp_Attributes;

/* Definition of the data structure containing an IP Group address	*/
/* and the process handle of the child process, which is handling	*/
/* this group. The ip_igmp_rte_intf process creates	this data		*/
/* structure for each IP Group address it encounters and stores it	*/
/* in a list. When an IGMP message is received for an IP Group, the	*/
/* ip_igmp_rte_intf process gets the process handle of the child	*/
/* process, which is handling the group from the list and invokes	*/
/* the child process												*/
/* Note: This data structure is used by both ip_igmp_rte_intf and	*/
/* ip_igmp_rte_grp processes										*/
typedef struct
	{
	IpT_Address     ip_grp_addr;        /* IP Group address                    */
	Prohandle       child_ph;	       	/* Process handle of the child process */
	} IpT_Igmp_Rte_Grp_Elem;

/* Definition of the data structure used for communication between	*/
/* IGMP (child)	processes and IP (parent) process. This	data		*/
/* structure is used in the parent-to-child memory between IP and	*/
/* IGMP processes													*/
typedef struct
	{
	IpT_Igmp_Host_Ptc_Type   type;		      /* This field determines the type of information	*/
											  /* contained in the parent-to-child memory.		*/

	IpT_Address              ip_grp_addr;     /* The IP group address an application on the		*/
											  /* host is joining/leaving 						*/

	int                      major_port;	  /* The interface on which an application on the   */
											  /* host is joining/leaving the IP group. In the   */
											  /* case where an IGMP message is received or      */
											  /* or being sent, this is the interface on which  */
											  /* message was recvd or being sent				*/
	
	int						 minor_port;	  /* The minor port for the above major port on	  	*/
											  /* which the host is joining/leaving the IP group.*/
	
	int                      application_port;/* port number this application will listen on.	 */
	} IpT_Mcast_Ptc_Info;

/* Definition of the data structure passed as argument memory when	*/
/* IP process (parent) invokes IGMP Router Interface (child) 		*/
/* process to initialize it. This data structure contains the IP	*/
/* address and interface number of the IP interface the	child 		*/
/* process is handling. This data structure is also used as			*/
/* argument memory between IGMP Router Interface (parent) process	*/
/* and IGMP Router Group (child) process. This is used when the		*/
/* parent process invokes the child process to initialize it. In	*/
/* this case the ip_addr field represents the IP group address the	*/
/* IGMP Router Group child process is going to handle				*/
typedef struct
	{
	IpT_Address			ip_address;			/* IP address of the IP interface or IP group	*/
											/* address the IGMP Router Group child process	*/
											/* is going to handle							*/

	int					interface_number;	/* Interface number of the IP interface			*/
	
	char*				intf_name;			/* Interface name.								*/

	Prohandle			pim_sm_ph;			/* PIM-SM process's handle						*/

	List*				list_ptr;			/* Pointer to the list containing				*/
											/* IpT_Igmp_Rte_Grp_Elem data structures. This	*/
											/* field is used only between IGMP Router		*/
											/* Interface (parent) and IGMP Router Group		*/
											/* (child) processes							*/
	
	IpT_Igmp_Attributes*	igmp_attr_ptr;	/* Pointer to interface attribute values.		*/
	
	double				mcast_start_time;	/* Multicast Start Time. IGMP should start 		*/
											/* at this time.								*/

	/* Statistic handles for IGMP messages sent/received, both in bits/sec and packets/sec	*/
	Stathandle			local_num_igmp_sent_bps_hndl;
	Stathandle			local_num_igmp_sent_pps_hndl;
	Stathandle			local_num_igmp_recvd_bps_hndl;
	Stathandle			local_num_igmp_recvd_pps_hndl;
	} IpT_Igmp_Rte_Arg_Memory;


/****** Procedures ******************/
IpT_Igmp_Attributes*        	ip_igmp_read_attributes (char* intf_name, Objid module_object_id, Log_Handle loghndl);
Packet*                     	ip_igmp_create_igmp_msg (IpT_Igmp_Msg_Type type, int max_resp_time,
									IpT_Address ip_grp_addr);
Packet*                     	ip_igmp_create_ipdgram (Packet* igmp_pkptr, IpT_Address dest_grp_addr);
IpT_Igmp_Msg_Type           	ip_igmp_get_igmp_msg_type (Packet* igmp_pkptr, Boolean* is_gs_query_msg);
IpT_Igmp_Rte_Grp_Elem*      	ip_igmp_rte_get_grp_elem (List* list_ptr, IpT_Address ip_grp_addr);
void                        	ip_igmp_rte_delete_grp_elem (List* list_ptr, IpT_Address ip_grp_addr);
IpT_Igmp_Rte_Grp_Elem*      	ip_igmp_rte_grp_elem_alloc (void);
void                        	ip_igmp_rte_grp_elem_dealloc (IpT_Igmp_Rte_Grp_Elem* rte_grp_elem_ptr);
IpT_Igmp_Rte_Pim_Sm_Arg_Mem*	ip_igmp_rte_pim_sm_arg_mem_alloc (void);
void							ip_igmp_rte_pim_sm_arg_mem_dealloc (IpT_Igmp_Rte_Pim_Sm_Arg_Mem* pim_sm_arg_mem_ptr);
void			    			ip_igmp_support_error (const char* msg1, const char* msg2, const char* msg3);
void			    			ip_igmp_support_msg (const char* msg);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _IP_IGMP_SUPPORT_H_INCL_ */
