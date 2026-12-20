/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_support.h (6429 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* ip_support.ex.c: 				*/
/* IP support package.				*/


/****************************************/
/*     Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IP_SUP_H_INCL_
#define _IP_SUP_H_INCL_

/* ---- (SECTION_INCLUDE) INCLUE FILES ---- */

#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <tcp_seg_sup.h>
#include <udp_dgram_sup.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SD) DATA TYPES ---- */

/* Structure to define a set of IP traffic characteristics. This*/
/* is used in ATM/FR for defining the characteristics supported	*/
/* by a connection.												*/
typedef struct 
	{
	char*           name;
	int*			supported_app_type_array;
	int				supported_app_type_count;
	int*            supported_tos_array;
	int             supported_tos_count;
	int*            supported_protocol_array;
	int             supported_protocol_count;
	InetT_Address *	supported_src_addr_array;
	int             supported_src_addr_count;
	InetT_Address *	supported_dest_addr_array;
	int             supported_dest_addr_count;
	int*			supported_src_port_array;
	int				supported_src_port_count;
	int*			supported_dest_port_array;
	int				supported_dest_port_count;
	} IpT_Traf_Characteristic_Desc;


/* Structure containing the IP QoS Characteristics info of an IP*/
/* datagram. This is used in ATM/FR for selecting a connection 	*/
/* when there are more than one between a source & destination	*/
typedef struct
	{
	int				tos;                    		/* Type of Service of the packet.			*/
	int             protocol;               		/* protocol of the packet.					*/
	InetT_Address	source_address;					/* Source IP address of the packet.			*/
	InetT_Address	dest_address;					/* Destination IP address of the packet		*/
	int				source_port;					/* Source port number.						*/
	int				destination_port;				/* Destination port number.					*/
	} IpT_Qos_Matching_Info;

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

DLLEXPORT char*
inet_address_to_nodename (const InetT_Address ip_address, char* node_name);

#define ip_address_to_nodename(_ip_addr, _name)	(inet_address_to_nodename (inet_address_from_ipv4_address_create (_ip_addr), _name))

DLLEXPORT void
inet_address_to_hname (InetT_Address ip_address, char* hname);

#define	ip_address_to_hname(_ip_addr, _hname)		(inet_address_to_hname (inet_address_from_ipv4_address_create (_ip_addr), _hname))

DLLEXPORT InetT_Address
inet_support_address_from_node_id_get (Objid node_objid, InetT_Addr_Family addr_family);

#define	ip_support_address_from_node_id_get(_node_objid) \
	(inet_ipv4_address_get (inet_support_address_from_node_id_get ((_node_objid), InetC_Addr_Family_v4)))

#define ip_addr_from_node_id	ip_support_address_from_node_id_get

DLLEXPORT void
ip_support_ip_address_and_mask_from_interface_name_get (struct IpT_Rte_Module_Data *iprmd_ptr, const char* intf_name,
                                IpT_Address* intf_addr_ptr, IpT_Address* intf_mask_ptr);

DLLEXPORT void
inet_support_ip_address_and_mask_from_interface_name_get (struct IpT_Rte_Module_Data *iprmd_ptr, const char* intf_name,
                                InetT_Address* intf_addr_ptr, InetT_Subnet_Mask* intf_mask_ptr);

#define ip_support_interface_table_obtain(iprmd_pptr, node_objid) {*iprmd_pptr = ip_support_module_data_get (node_objid);}

DLLEXPORT Boolean 
ip_characteristic_match (IpT_Traf_Characteristic_Desc* conn_char_desc_ptr,
	IpT_Qos_Matching_Info* pkt_char_desc_ptr);

DLLEXPORT void
ip_characteristic_match_info_destroy (IpT_Qos_Matching_Info* pvx_matching_info_ptr);

DLLEXPORT IpT_Qos_Matching_Info*
ip_characteristic_match_info_create (void);

DLLEXPORT void
ip_characteristic_match_info_init (Packet* pkptr, IpT_Qos_Matching_Info* pvc_matching_info_ptr);	

OmsT_Ext_File_Handle
ip_support_addr_err_log_file_handle_get (void);	

DLLEXPORT Objid
inet_support_node_id_from_ip_address_get (InetT_Address node_ip_addr);

#define inet_address_to_nodeid	inet_support_node_id_from_ip_address_get

#define	ip_support_node_id_from_ip_address_get(_addr)	(inet_support_node_id_from_ip_address_get \
														 (inet_address_from_ipv4_address_create (_addr)))

#define ip_address_to_nodeid	ip_support_node_id_from_ip_address_get

DLLEXPORT Objid
ip_support_node_id_from_name_get (char* node_name, Objid subnet_id);

DLLEXPORT void
ip_support_module_data_htable_entry_add (struct IpT_Rte_Module_Data* iprmd_ptr);

DLLEXPORT struct IpT_Rte_Module_Data*
ip_support_module_data_get (Objid node_objid);

DLLEXPORT IpT_Interface_Info*
ip_support_iface_from_name_get (List* interface_table_lptr, const char* intf_name);

DLLEXPORT void
ip_support_traf_characteristic_destroy (IpT_Traf_Characteristic_Desc* traf_char_ptr);

DLLEXPORT IpT_Traf_Characteristic_Desc*
ip_support_traf_characteristic_copy (IpT_Traf_Characteristic_Desc* traf_char_ptr);

DLLEXPORT IpT_Tracer_Pkt_IP_Info*
ip_support_tracer_pk_info_copy_proc (IpT_Tracer_Pkt_IP_Info* data_ptr, int size);

DLLEXPORT void
ip_support_tracer_pk_info_dealloc_proc (IpT_Tracer_Pkt_IP_Info* data_ptr);

DLLEXPORT int
ip_support_num_ip_nodes_get (void);

DLLEXPORT Compcode
inet_support_conv_addresses_choose (Objid src_objid, Objid dest_objid, InetT_Address* src_addr_ptr, InetT_Address* dest_addr_ptr);	

DLLEXPORT void
ip_support_version_preference_get (InetT_Addr_Family* preference1_ptr, InetT_Addr_Family* preference2_ptr);

DLLEXPORT Compcode
ip_support_demand_info_read (IpT_Conversation_Info* ip_conv_info_ptr, Objid demand_objid, const char** reason_sptr);

DLLEXPORT Compcode
ip_support_mcast_demand_info_read (IpT_Conversation_Info* ip_conv_info_ptr, Objid demand_objid, const char** reason_sptr);

DLLEXPORT void
ip_support_ip_pkt_socket_info_contents_destroy (IpT_Pkt_Socket_Info* socket_info_ptr);

DLLEXPORT void
ip_support_demand_addresses_reresolve_if_v6ll (IpT_Conversation_Info* ip_conv_info_ptr, Objid demand_objid);

DLLEXPORT void
ip_support_dual_msfc_devices_exist_status_set (void);

DLLEXPORT Boolean
ip_support_dual_msfc_devices_exist (void);	

DLLEXPORT Boolean
ip_support_address_is_msfc_alt_addr (IpT_Address addr, char* node_name, char* intf_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* _IP_SUP_H_INCL_ */
