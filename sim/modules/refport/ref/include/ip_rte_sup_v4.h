/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_rte_sup_v4.h (2077 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ip_rte_sup_v4.h							*/
/* Definitions of IP functions and data 	*/
/* structures shared by IP and any higher	*/
/* layer using IP routing services.			*/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IP_RTE_SUP_H_INCL_
#define _IP_RTE_SUP_H_INCL_

/** Include directives.					**/
#include <opnet.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_cmn_rte_table.h>
#include <ip_dgram_sup.h>
#include <ip_notif_log_support.h>
#include <nato.h>

#if defined (__cplusplus)
extern "C" {
#endif

#define	IP_ADDR_INDEX_INVALID			-1
#define IP_SRC_ADDR_UNDEFINED			-1
#define IP_OUTSTRM_INVALID				-1
#define	IP_BROADCAST_ALL_INTERFACES		-1
#define IP_NEIGHBOR_NOTIFICATION		-1


/* IpT_Rte_Rsvp_Route. Defines routing parameters sent with RSVP packet	*/
/* to IP. Used to force IP to forward the RSVP packet on interfaces		*/
/* specified by RSVP and is carried in ip_rte_req ICI.					*/
typedef struct
	{
	int				output_intf_index;
	IpT_Address		next_hop_addr;
	} IpT_Rte_Rsvp_Route;

/* Functions prototypes.	*/
Compcode 	ip_rte_local_gateway_find (struct IpT_Rte_Module_Data *iprmd_ptr, InetT_Address *next_hop_addr_ptr,
				IpT_Port_Info* port_info_ptr);
Compcode 	ip_rte_other_iface_addr_find (struct IpT_Rte_Module_Data* iprmd_ptr, int iface_index, 
				IpT_Address *next_hop_addr_ptr);
void		ip_rte_qos_attr_config_info (void);
void		ip_rte_queuing_profiles_defaults_register (void);
void		ip_rte_car_profiles_defaults_register (void);

/* Protoypes for functions defined in ip_attr_def_support.ex.c */
void    	ip_rte_attr_config_info (void);
void    	ip_rte_compression_info_defaults_register (void);
void    	ip_rte_icmp_ping_options_defaults_register (void);
 
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _IP_RTE_SUP_H_INCL_ */
