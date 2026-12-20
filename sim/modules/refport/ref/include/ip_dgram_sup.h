/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_dgram_sup.h (11389 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IP_DGRAM_SUP_H_INCL_
#define _IP_DGRAM_SUP_H_INCL_

/** Include directives.					**/
#include <opnet.h>
#include <ip_higher_layer_proto_reg_sup.h>
#include <oms_data_def.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Length of a standard IPv4 datagram header.	*/
#define IPC_DGRAM_HEADER_LEN_BYTES			20
#define IPC_DGRAM_HEADER_LEN_BITS			160

/* Length of a standard IPv6 datagram header.	*/
#define IPV6C_DGRAM_HEADER_LEN_BYTES		40
#define IPV6C_DGRAM_HEADER_LEN_BITS			320

/* Length of an IPv6  Fragment extension header.*/
#define IPV6C_DGRAM_FRAG_HEADER_LEN_BYTES	8
#define IPV6C_DGRAM_FRAG_HEADER_LEN_BITS	64

/* Numbered fields of zero length used for special purposes.	*/
#define IPC_DGRAM_FD_INDEX_VRF_INDEX		1000
#define IPC_DGRAM_FD_INDEX_ROUTE_RECORD		500	/* must be same as OMSC_RR_FD_INDEX	*/
#define IPC_DGRAM_FD_INDEX_6PE				501	

/*	The IP datagram is also capable of carrying	*/
/*	various "options" along with the data field	*/
/* 	(e.g., record route -- to store the route	*/
/*	path a datagram took to get to the dest.)	*/
/*	Define supported option types and option	*/
/*	that will be set in the IP datagram.		*/
typedef enum IpT_Option_Type
	{
	IpC_Option_Unspec = -1,
	IpC_Option_Record_Route = 7
	} IpT_Option_Type;

/*  Loss priority set using a firewall filter.	*/
typedef enum IpT_Dgram_Loss_Priority
	{
	IpC_Dgram_Loss_Priority_Unset = -1,
	IpC_Dgram_Loss_Priority_Low = 0,
	IpC_Dgram_Loss_Priority_High = 1
	} IpT_Dgram_Loss_Priority;

typedef struct
	{
	/* Type of Option contained in the datagram	*/
	IpT_Option_Type		type;

	/* Length of the route count in the route	*/
	/* data field of the options field.			*/
	int					length;

	/* List of IP interface addresses traversed	*/
	/* by the IP datagram to reach destinaiton.	*/
	/* (entries are of type IpT_Icmp_Ping_Data)	*/
	List*				route_data_lptr;
	} IpT_Dgram_Options;


/* Information added by each IP-enabled node	*/
/* traversed by a ping message.					*/
typedef struct
	{
	/* IP address of the interface traversed.   */
	InetT_Address			ip_address;			

	/* Time at which information is being		*/
	/* recorded. This is used to compute the	*/
	/* delay experienced from the previous hop. */
	double					current_entry_time;
	
	/* MPLS Info, if the ping packet traverses	*/
	/* an LSP									*/
	int						mpls_label;
	int						mpls_exp;
	} IpT_Icmp_Ping_Data;

/* Data structure used to store IPv6 		*/
/* extension headers information. 			*/
typedef struct 
	{
	/* The list stores the extension 		*/
	/* headers.								*/
	List* 	headers_lptr;	

	/* IPv6 extension headers: copy counter	*/
	/* This field is used to keep track of 	*/
	/* how many copies of the datagram 		*/
	/* exist so they share the same 		*/
	/* extension headers list. The extension*/
	/* header list will be destroyed when no*/
	/* more copies of the datagram are left.*/
	int		copy_counter;
	} IpT_Ipv6_Extension_Headers_Data;

/*  Data structure for fields in the	*/
/*  ip datagram.						*/
typedef struct
    {
	OpT_Packet_Size		orig_len;
	int					ident;
	OpT_Packet_Size		frag_len;	/* payload_length for IPv6	*/
									/* For IPv6 pkts this does not include the length	*/
									/* of the fragmentation header.						*/
	int					ttl;		/* hop_limit for IPv6		*/
	InetT_Address		src_addr;
	InetT_Address		dest_addr;
	int					protocol;	/* next_hdr for IPv6		*/
	int					tos;		/* traffic_class for IPv6	*/
	int					offset;		/* The offset of this fragment */
	char *              traffic_class; /* Traffic class name should be a const char*. */
                                       /* Memory is allocated globally.               */	
                                      

	/* The following two fields are for ECN - RFC#3168.	*/
	/* The ECT field is set in the datagram only if the	*/
	/* transport protocol is capable of handling the	*/
	/* explicit congestion notification.  The CE bit	*/
	/* actually contains information about congestion.	*/ 
	int						CE;
	int						ECT;

	/* This bit is used for specifying the don't fragmet	*/
	/* bit within an IP packet.  Set to 0, fragmenting is	*/
	/* allowed, but when set to 1, the packet will not be	*/
	/* fragmented, but instead will be dropped if it must be*/
	/* fragmented along the path to the destination.		*/
	int						DF;

	/* The remaining fields are for		*/
	/* simulation efficiency, and are 	*/
	/* not actual fields in a packet.	*/
	int					    frag;
	int					    connection_class;
	int					    src_internal_addr;
	int					    dest_internal_addr;
	IpT_Compression_Method  compression_method;
	OpT_Packet_Size  	    original_size;
	OpT_uInt8				options_field_set;	/* Boolean field, uint8 is being used to conserve memory.	*/
	OpT_uInt8				tunnel_pkt_at_src;	/* Boolean set to true in outer pkt at src of tunnel		*/
	double					decompression_delay;
	InetT_Address			next_addr;

	/* The tunnel destination ip address*/
	/* is used to tunnel an ip datagram */
	/* in ip in the case of voluntary   */
	/* tunneling. It is NOT a standard  */
	/* field in ip.                     */
	InetT_Address			tunnel_end_addr;
	InetT_Address			net_addr_tunneled;
	void*					tunnel_ptr;
	double 					tunnel_start_time;

	/* VPN Stamp time to hold the time when packet enters a VPN	*/
	double					vpn_stamp_time;
	
	/* Mobile IP related fields */
	int						icmp_type;
	int						encap_count;

	/* IPv6 extension headers container.	*/	
	IpT_Ipv6_Extension_Headers_Data*	ipv6_extension_hdr_info_ptr;	

    /* Field to store source stat handle, Number of Hops */
    Stathandle*             src_num_hops_stat_hndl_ptr;
	} IpT_Dgram_Fields;

/* Data structure to carry the information set in a packet	*/
/* using a firewall filter.									*/
typedef struct IpT_Dgram_Rte_Map_Set_Info
	{
	int                         queue_number; 
	char*						forwarding_class;
	IpT_Dgram_Loss_Priority		loss_priority;
	char*						policer_name;
	} IpT_Dgram_Rte_Map_Set_Info;

/*	Data structure for fields in the ip_rte_ind ici.	*/
typedef struct
	{
	InetT_Address		interface_received;
	int					major_port_received;
	int					minor_port_received;
	int					intf_recvd_index;
	int					slot_index;
	int					processed;
	InetT_Address		dest_addr;
	InetT_Address 		next_addr;
	int					outstrm;
	int					outslot;
	int					mtu;	
	int					multicast_major_port;
	int 				multicast_minor_port;

	int					instrm;
	int					interface_type;
	int					pkt_dest_type;
	double				pkt_insertion_time;
	double				iface_load;
	double				iface_speed;
	double				iface_reliability;
	int					output_mtu;
	int					broadcast;
	int					higher_layer;
	int					destroy_pkt;
	int					output_intf_index;
	int					output_subintf_index;
	double				comp_decomp_delay;
	int					decompress;
	double 				compressed_size;
	double				proxy_delay;
	double				vpn_delay;
	Boolean				mpls_redirect;
	Boolean				packet_is_labeled;
	char*				mpls_fec_name;
	unsigned long		num_tracer_info;
	struct IpT_Tracer_Info*	tracer_info_array;
	char*				drop_reason;

	/* Fields for MANET	*/
	Boolean				manet_redirect;
	int					manet_protocol_type;

	/* Fields for BGP/MPLS VPNs				*/
	char*				pe_vrf_name;

	/* Fields for HSRP						*/
	IpT_Address			virtual_ip_address;
	int					virtual_mac_address;

	/* Interface on which packet was received */
	const char*			input_intf_name;

	/* If fields like forwarding class, loss	*/
	/* priority are set using a firewall filter	*/
	/* that information is stored in this field	*/
	IpT_Dgram_Rte_Map_Set_Info	rte_map_set_info;
	} IpT_Rte_Ind_Ici_Fields;

/* Define IP datagram's header length	*/
#define IPC_DGRAM_HDR_LEN				20

/*	Macros used while setting packet	*/
/*	fields.								*/
#define	IPC_TTL_UNSET			  		-1
#define IPC_COMPRESSION_NOT_USED        -1.0

/* Function Macros.						*/
#define ip_dgram_fields_dest_addr_get(_pk_fd_ptr)		(inet_ipv4_address_get ((_pk_fd_ptr)->dest_addr))
#define ip_dgram_fields_src_addr_get(_pk_fd_ptr)		(inet_ipv4_address_get ((_pk_fd_ptr)->src_addr))
#define ip_dgram_fields_dest_addr_set(_pk_fd_ptr,_addr)	((_pk_fd_ptr)->dest_addr = inet_address_from_ipv4_address_create_invalid_check (_addr))
#define ip_dgram_fields_src_addr_set(_pk_fd_ptr, _addr)	((_pk_fd_ptr)->src_addr  = inet_address_from_ipv4_address_create_invalid_check (_addr))

/*	Function Prototypes					*/
void					ip_dgram_package_init (void);
Packet*					ip_dgram_create (void);
void					ip_dgram_fields_set (Packet* ip_dgram_ptr, IpT_Dgram_Fields* pk_fd_ptr);
IpT_Dgram_Fields*		ip_dgram_fields_access (Packet* ip_dgram_ptr);
const IpT_Dgram_Fields*	ip_dgram_fields_access_read_only (Packet* ip_dgram_ptr);
IpT_Dgram_Fields*		ip_dgram_fields_get (Packet* ip_dgram_ptr);
void					ip_dgram_data_pkt_set (Packet* ip_dgram_ptr, Packet* hl_data_pkptr);
Packet*					ip_dgram_data_pkt_get (Packet* ip_dgram_ptr);
IpT_Dgram_Fields*   	ip_dgram_fdstruct_create ();
IpT_Dgram_Fields*   	ip_dgram_fdstruct_copy (IpT_Dgram_Fields* pk_fd_ptr);
void                 	ip_dgram_fdstruct_destroy (IpT_Dgram_Fields* pk_fd_ptr);
void					ip_dgram_fields_pkprint (void* pk_fd_void_ptr, Prg_List* output_list);
void					ip_dgram_protocol_pkprint (char* protocol, Prg_List* output_list);

void					ip_dgram_extension_headers_info_destroy (IpT_Dgram_Fields* pk_fdstruct_ptr);

IpT_Dgram_Options*   	ip_dgram_options_struct_create ();
IpT_Dgram_Options*   	ip_dgram_options_struct_copy (IpT_Dgram_Options* pk_options_ptr);
void                 	ip_dgram_options_struct_destroy (IpT_Dgram_Options* pk_options_ptr);
void					ip_dgram_options_pkprint (void* pk_options_void_ptr, Prg_List* output_list);
char*					ip_dgram_option_name_find (IpT_Option_Type option_type);

IpT_Rte_Ind_Ici_Fields*	ip_rte_ind_ici_fdstruct_create ();
IpT_Rte_Ind_Ici_Fields* ip_rte_ind_ici_fdstruct_copy (IpT_Rte_Ind_Ici_Fields* orig_ici_fdstruct_ptr);
void					ip_rte_ind_ici_fdstruct_destroy (IpT_Rte_Ind_Ici_Fields* ici_fdstruct_ptr);
void					ip_rte_ind_ici_fields_set (Ici* ip_rte_ind_ici_ptr, IpT_Rte_Ind_Ici_Fields* ici_fdstruct_ptr);
IpT_Icmp_Ping_Data*		ip_icmp_ping_data_copy (IpT_Icmp_Ping_Data* orig_ping_data_ptr);

IpT_Dgram_Rte_Map_Set_Info* 		ip_dgram_rte_map_set_info_create ();
IpT_Dgram_Rte_Map_Set_Info* 		ip_dgram_rte_map_set_info_copy (IpT_Dgram_Rte_Map_Set_Info*);
void 								ip_dgram_sup_ipv6_extension_hdr_size_add (Packet** pkpptr, IpT_Dgram_Fields** pk_fd_pptr, int ext_hdr_type, int forced_size);
IpT_Ipv6_Extension_Headers_Data*	ip_dgram_extension_header_struct_create (void);

InetT_Addr_Family		ip_dgram_hdr_version_get (IpT_Dgram_Fields*	hdr_ptr);

#define ip_dgram_version_get(pkptr) (ip_dgram_hdr_version_get (ip_dgram_fields_access (pkptr)))
#define	ip_dgram_overhead_bits_get(pkptr) (ip_dgram_version_get(pkptr)==InetC_Addr_Family_v4?IPC_DGRAM_HEADER_LEN_BITS:IPV6C_DGRAM_HEADER_LEN_BITS)					
#define ip_dgram_hdr_len_bits_get(hdr_ptr) (ip_dgram_hdr_version_get(hdr_ptr)==InetC_Addr_Family_v4?IPC_DGRAM_HEADER_LEN_BITS:IPV6C_DGRAM_HEADER_LEN_BITS)	


#define ip_dgram_rte_map_set_info_destroy(_ip_dgram_set_info_ptr)	op_prg_mem_free (_ip_dgram_set_info_ptr)

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _IP_DGRAM_SUP_H_INCL_ */


