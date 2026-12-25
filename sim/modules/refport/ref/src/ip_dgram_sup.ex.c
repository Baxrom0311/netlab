/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_dgram_sup.ex.c (45741 bytes, 1269 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** ip_dgram_sup.ex.c				**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.	**/
#include <opnet.h>
#include <ip_addr_v4.h>
#include <oms_data_def.h>
#include <ip_dgram_sup.h>
#include <ip_notif_log_support.h>
#include <ip_higher_layer_proto_reg_sup.h>
#include <string.h>
#include "ip_rte_support.h"
#include "mobile_ip_support.h"
#include "ipv6_extension_headers_defs.h"
#include "ipv6_extension_headers_sup.h"	

extern int	mobility_msg_size_in_bits [MIPV6C_MOB_MSG_COUNT];
extern char mobility_msg_name_tbl [MIPV6C_MOB_MSG_COUNT][32];

/* Macro definition for string handling.	*/
#define PKPRINT_STRING_INSERT(str, contents, list)					\
	{										\
	str = (char*) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));	\
	strcpy (str, contents);								\
	op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);				\
	}		

/*  Variables defined for Pooled Memeory allocation for IP fields.	*/
static Pmohandle        ip_dgram_fdstruct_pmh;

/*  Variables defined for Pooled Memeory allocation for IP options.	*/
static Pmohandle        ip_dgram_options_struct_pmh;

/*	Variables defined for Pooled memory allocation for ip_rte_ind ICI fields.	*/
static Pmohandle		ip_rte_ind_ici_fdstruct_pmh;

/* Pool memory handle for IpT_Dgram_Rte_Map_Set_Info.				*/
static Pmohandle		ip_dgram_rte_map_set_info_pmh;

/* Pool memory handle for IpT_Ipv6_Extension_Headers_Data.			*/
static Pmohandle		ip_dgram_extension_headers_info_pmh;		

/* Variable to store the index of the "fields" field in the			*/
/* ip_dgram_v4 packet format.										*/
static int				ip_dgram_fields_index = OPC_FIELD_INDEX_INVALID;

/* Variable to store the index of the "data" field in the			*/
/* ip_dgram_v4 packet format.										*/
static int				ip_dgram_data_field_index = OPC_FIELD_INDEX_INVALID;

/* Local functions.	*/
#define ip_dgram_rte_map_set_info_mem_alloc()	((IpT_Dgram_Rte_Map_Set_Info*) op_prg_pmo_alloc (ip_dgram_rte_map_set_info_pmh))

void
ip_dgram_package_init (void)
	{
	static Boolean	ip_dgram_package_initialized = OPC_FALSE;

	/* Initializes all the global variables.						*/

	FIN (ip_dgram_package_init ());

	/* Perform the intialization only if it has not been already	*/
	/* done.												 		*/
	if (OPC_FALSE == ip_dgram_package_initialized)
		{
		/* Initialize the pool memory object handle for the			*/
		/* IpT_Dgram_Fields structure.								*/
        ip_dgram_fdstruct_pmh = op_prg_pmo_define ("IP datagram packet fields", sizeof (IpT_Dgram_Fields), 1000);

		/* Initialize the print procedure for the structures.		*/ 
		op_pk_format_print_proc_set ("ip_dgram_v4", "fields", ip_dgram_fields_pkprint);

		/* Pool memory object for the IpT_Dgram_Options structure.	*/
        ip_dgram_options_struct_pmh = op_prg_pmo_define ("IP datagram packet options", sizeof (IpT_Dgram_Options), 64);

		/* Initialize the print procedure for the structures.		*/ 
		op_pk_format_print_proc_set ("ip_dgram_v4", "options", ip_dgram_options_pkprint);

		/* Pool memory object for the IpT_Rte_Ind_Ici_Fields		*/
		/* structure.												*/
	 	ip_rte_ind_ici_fdstruct_pmh = op_prg_pmo_define ("IP route indication ICI fields", sizeof (IpT_Rte_Ind_Ici_Fields), 128);

		/* Pool memory object for the IpT_Dgram_Rte_Map_Set_Info	*/
		/* structure.												*/
	 	ip_dgram_rte_map_set_info_pmh = op_prg_pmo_define ("IP Dgram Route Map Set Info", sizeof (IpT_Dgram_Rte_Map_Set_Info), 128);
		
		/* Pool memory object for IpT_Ipv6_Extension_Headers_Data	*/
		/* structure.												*/
		ip_dgram_extension_headers_info_pmh =  op_prg_pmo_define ("IP Dgram Extension Headers Info", sizeof (IpT_Ipv6_Extension_Headers_Data), 128);

		/* Initialize the variable that stores the index of the		*/
		/* 'fields' field in the ip_dgram_v4 packet format.			*/
		ip_dgram_fields_index = op_pk_name_to_index ("ip_dgram_v4", "fields");
		ip_dgram_data_field_index = op_pk_name_to_index ("ip_dgram_v4", "data");

		/* Set the flag indicating that the initialization is		*/
		/* complete.												*/
		ip_dgram_package_initialized = OPC_TRUE;
		}

	FOUT;
	}

Packet*
ip_dgram_create (void)
	{
	Packet*			ip_pkt_ptr;

	/** Creates an IPv4 or an IPv6 datagram.						*/

	FIN (ip_dgram_create (void));

	/* Create an ip_dgram_v4 packet.								*/
	ip_pkt_ptr = op_pk_create_fmt ("ip_dgram_v4");

	/* Return the newly created IP datagram.						*/
	FRET (ip_pkt_ptr);
	}

void
ip_dgram_fields_set (Packet* ip_dgram_ptr, IpT_Dgram_Fields* pk_fd_ptr)
	{
	int					header_size;

	/** Sets the given fields structure in an IP datagram.			**/
	
	FIN (ip_dgram_fields_set (ip_dgram_ptr, pk_fd_ptr));

	/* Compute the size of the IP header. The size of the header	*/
	/* depends on whether it is an IPv4 packet or an IPv6 packet.	*/
	if (InetC_Addr_Family_v6 == inet_address_family_get (&(pk_fd_ptr->dest_addr)))
		{
		header_size = IPV6C_DGRAM_HEADER_LEN_BITS;
		}
	else
		{
		header_size = IPC_DGRAM_HEADER_LEN_BITS;
		}

	/* Set the given structure in the packet.						*/
	op_pk_fd_set (ip_dgram_ptr, ip_dgram_fields_index, OPC_FIELD_TYPE_STRUCT,
		pk_fd_ptr, header_size, ip_dgram_fdstruct_copy, ip_dgram_fdstruct_destroy,
		sizeof (IpT_Dgram_Fields));

	FOUT;
	}

IpT_Dgram_Fields*
ip_dgram_fields_access (Packet* ip_dgram_ptr)
	{
	IpT_Dgram_Fields*	pk_fd_ptr;

	/** Get a handle to the IP header of a given datagram.			**/
	/** Do not strip the field from the packet. Return OPC_NIL if	**/
	/** the access operation fails.									**/

	FIN (ip_dgram_fileds_access (ip_dgram_ptr));

	/* Use op_pk_fd_access_ptr to access the value of the "fields"	*/
	/* field.														*/
	if (op_pk_fd_access_ptr (ip_dgram_ptr, ip_dgram_fields_index, (void**) &pk_fd_ptr) == OPC_COMPCODE_SUCCESS)
		{
		FRET (pk_fd_ptr);
		}
	
	FRET (OPC_NIL);
	}

const IpT_Dgram_Fields*
ip_dgram_fields_access_read_only (Packet* ip_dgram_ptr)
	{
	const IpT_Dgram_Fields*	pk_fd_ptr;

	/** Get a handle to the IP header of a given datagram.			**/
	/** Do not strip the field from the packet. Return OPC_NIL if	**/
	/** the access operation fails.									**/

	FIN (ip_dgram_fileds_access_read_only (ip_dgram_ptr));

	/* Use op_pk_fd_access_ptr to access the value of the "fields"	*/
	/* field.														*/
	if (op_pk_fd_access_read_only_ptr (ip_dgram_ptr, ip_dgram_fields_index, (const void**) &pk_fd_ptr) == OPC_COMPCODE_SUCCESS)
		{
		FRET (pk_fd_ptr);
		}
	
	FRET (OPC_NIL);
	}

IpT_Dgram_Fields*
ip_dgram_fields_get (Packet* ip_dgram_ptr)
	{
	IpT_Dgram_Fields*	pk_fd_ptr;

	/** Get a handle to the IP header of a given datagram.			**/
	/** Note that this function will strip the field from the packet**/
	/** Return OPC_NIL if the operation fails.						**/	

	FIN (ip_dgram_fields_get (ip_dgram_ptr));

	/* Use op_pk_fd_access_ptr to access the value of the "fields"	*/
	/* field.														*/
	if (op_pk_fd_get_ptr (ip_dgram_ptr, ip_dgram_fields_index, (void**) &pk_fd_ptr) == OPC_COMPCODE_SUCCESS)
		{
		FRET (pk_fd_ptr);
		}
	
	FRET (OPC_NIL);
	}

void
ip_dgram_data_pkt_set (Packet* ip_dgram_ptr, Packet* hl_data_pkptr)
	{
	/** Set a higher layer packet in the "data" field of the		**/
	/** IP datagram.												**/

	FIN (ip_dgram_data_pkt_set (ip_dgram_ptr, hl_data_pkptr));

	/* Set the bulk size of the IP datagram to be the size of the	*/
	/* higher layer packet.											*/
	op_pk_bulk_size_set (ip_dgram_ptr, op_pk_total_size_get (hl_data_pkptr));

	/* Use op_pk_fd_set to set the "data" field.					*/
	op_pk_fd_set_pkt (ip_dgram_ptr, ip_dgram_data_field_index, hl_data_pkptr, OPC_FIELD_SIZE_UNCHANGED);

	FOUT;
	}

Packet*	
ip_dgram_data_pkt_get (Packet* ip_dgram_ptr)
	{
	Packet* 	hl_data_pkptr;

	/** Return the higher layer packet stored in the "data" field of**/
	/** an IP datagram.												**/

	FIN (ip_dgram_data_pkt_get (ip_dgram_ptr));

	/* Use op_pk_fd_get_pkt to get the value of the data field.		*/
	if (OPC_COMPCODE_FAILURE ==
		op_pk_fd_get_pkt (ip_dgram_ptr, ip_dgram_data_field_index, &hl_data_pkptr))
		hl_data_pkptr = OPC_NIL;

	FRET (hl_data_pkptr);
	}

IpT_Dgram_Fields*
ip_dgram_fdstruct_create ()
    {
    IpT_Dgram_Fields*          pk_fdstruct_ptr;

    /*  Allocate memory for packet field structure and initialize   */
    /*  all components of the data structure. "Pooled" memory is    */
    /*  used to allocate ip datagram fields data structure			*/
    /*  allocation block since they are frequently created          */
    /*  and destroyed.                                              */
    FIN (ip_dgram_fdstruct_create ());

    pk_fdstruct_ptr = (IpT_Dgram_Fields *) op_prg_pmo_alloc (ip_dgram_fdstruct_pmh);
	if (pk_fdstruct_ptr == OPC_NIL)
		{
		op_sim_end ("Error in IP datagram support code", 
					"Unable to allocate memory for IP datagram fields.",
					OPC_NIL, OPC_NIL);
		}

    /*  Initialize all fields of the packet fields data structure   */
    pk_fdstruct_ptr->orig_len           = 0;
    pk_fdstruct_ptr->ident           	= 0;
    pk_fdstruct_ptr->frag_len           = 0;
    pk_fdstruct_ptr->offset				= 0;
	pk_fdstruct_ptr->ttl                = -1;
    pk_fdstruct_ptr->src_addr		    = INETC_ADDRESS_INVALID;
    pk_fdstruct_ptr->dest_addr			= INETC_ADDRESS_INVALID;
    pk_fdstruct_ptr->next_addr			= INETC_ADDRESS_INVALID;
    pk_fdstruct_ptr->protocol			= IpC_Protocol_Unspec;
    pk_fdstruct_ptr->frag				= 0;
    pk_fdstruct_ptr->tos				= 0;
    pk_fdstruct_ptr->CE					= 0;
    pk_fdstruct_ptr->ECT				= 0;
    pk_fdstruct_ptr->DF					= 0;
    pk_fdstruct_ptr->traffic_class			= OPC_NIL;
	
    pk_fdstruct_ptr->connection_class	= 0;
    pk_fdstruct_ptr->src_internal_addr  = IPC_FAST_ADDR_INVALID;
    pk_fdstruct_ptr->dest_internal_addr = IPC_FAST_ADDR_INVALID;
    pk_fdstruct_ptr->compression_method = IpC_No_Compression;
    pk_fdstruct_ptr->original_size      = 0;
	
	/* added for VPN tunnel */
    pk_fdstruct_ptr->tunnel_end_addr    = INETC_ADDRESS_INVALID;
    pk_fdstruct_ptr->net_addr_tunneled  = INETC_ADDRESS_INVALID;
    pk_fdstruct_ptr->tunnel_ptr			= OPC_NIL;
    pk_fdstruct_ptr->tunnel_start_time  = OPC_DBL_INVALID;
	
	/* Added for Mobile IP */
	pk_fdstruct_ptr->icmp_type 			= IcmpC_Type_Unspecified;
	pk_fdstruct_ptr->encap_count		= 0;
	
	/* Added for tunnels.	*/
	pk_fdstruct_ptr->tunnel_pkt_at_src	= OPC_FALSE;

    /* Added for Number of Hops stat handle */
	pk_fdstruct_ptr->src_num_hops_stat_hndl_ptr = OPC_NIL; 

	/* Added for IPv6 Extension Header support.	*/
	pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr = OPC_NIL;

    FRET (pk_fdstruct_ptr);
    }  

IpT_Dgram_Fields*
ip_dgram_fdstruct_copy (IpT_Dgram_Fields* pk_fd_ptr)
    {
    IpT_Dgram_Fields*  copy_pk_fd_ptr;
 
    /*  Copy the packet field structure.							*/
    FIN (ip_dgram_fdstruct_copy (pk_fd_ptr));
 
    /*  Allocate memory for packet field structure and copy it.		*/
    copy_pk_fd_ptr = (IpT_Dgram_Fields *) op_prg_pmo_alloc (ip_dgram_fdstruct_pmh);
	if (copy_pk_fd_ptr == OPC_NIL)
		{
		op_sim_end ("Error in IP datagram support code", 
					"Unable to allocate memory for copying IP datagram fields.",
					OPC_NIL, OPC_NIL);
		}

	*copy_pk_fd_ptr = *pk_fd_ptr;
 
	/* We need to do a 'deep' copy of the address fields.			*/
	copy_pk_fd_ptr->dest_addr = inet_address_copy (pk_fd_ptr->dest_addr);
	copy_pk_fd_ptr->src_addr  = inet_address_copy (pk_fd_ptr->src_addr);
	copy_pk_fd_ptr->next_addr = inet_address_copy (pk_fd_ptr->next_addr);
	copy_pk_fd_ptr->src_num_hops_stat_hndl_ptr = pk_fd_ptr->src_num_hops_stat_hndl_ptr;
	
	/* Copy IPv6 extension headers if needed.						*/
	if (ipv6_extension_header_exists (pk_fd_ptr))
		{
		/* If this packet carries IPv6 extension headers just 		*/
		/* increase the copy counter. All copies of the datagram 	*/
		/* share the same memory allocation for the extension 		*/
		/* headers then a counter keeps track of the number of 		*/
		/* existing copies so the memory gets deallocated when no 	*/
		/* more copies are left.									*/
		pk_fd_ptr->ipv6_extension_hdr_info_ptr->copy_counter = pk_fd_ptr->ipv6_extension_hdr_info_ptr->copy_counter + 1;				
		}
		
    FRET (copy_pk_fd_ptr);
    }
 
void
ip_dgram_fdstruct_destroy (IpT_Dgram_Fields* pk_fdstruct_ptr)
    {
    /*  Deallocate the packet structure memory.						*/
    FIN (ip_dgram_fdstruct_destroy (pk_fdstruct_ptr));

	inet_address_destroy (pk_fdstruct_ptr->src_addr);
	inet_address_destroy (pk_fdstruct_ptr->dest_addr);
	inet_address_destroy (pk_fdstruct_ptr->next_addr);
	inet_address_destroy (pk_fdstruct_ptr->tunnel_end_addr);
	inet_address_destroy (pk_fdstruct_ptr->net_addr_tunneled);

	/* IPv6 extension headers processing. Check if IPv6 extension	*/
	/* headers are included in this datagram. If yes: destroy the 	*/
	/* the extension headers.										*/
	if (pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr != OPC_NIL)
		ip_dgram_extension_headers_info_destroy (pk_fdstruct_ptr);

    op_prg_mem_free (pk_fdstruct_ptr);
    
    FOUT;
    }

void
ip_dgram_extension_headers_info_destroy (IpT_Dgram_Fields* pk_fdstruct_ptr)
	{
	List* 						ext_hdr_lptr;
	int   						headers_count;
	int							next_hdr;
	int							hdr_idx;
	Ipv6T_Mobility_Hdr_Info*	mob_hdr_info_ptr;
	Ipv6T_Routing_Hdr_Info*		route_hdr_info_ptr;
	Ipv6T_Destination_Hdr_Info* dest_hdr_info_ptr;	
	
	/** This function receives a double list pointer with 		**/
	/** extension headers and destroy all its contents 			**/
	/** including the list itself.								**/
	FIN (ip_dgram_extension_headers_info_destroy (IpT_Dgram_Fields* pk_fdstruct_ptr));
	
	/* If the source list is NIL abort.							*/
	if (pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr->headers_lptr  == OPC_NIL)
		FOUT;

	/* It this is the last copy of the extension headers 		*/
	/* information (couter == 0) then destroy it.				*/
	if (pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr->copy_counter <= 0)
		{
		/* Access the extension header list.						*/
		ext_hdr_lptr = (List *) pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr->headers_lptr;
	
		/* Set the type for the first extension header.				*/	
		next_hdr = pk_fdstruct_ptr->protocol;

		/* Obtain the number of extension headers contained in the 	*/
		/* list.													*/
		headers_count = op_prg_list_size (ext_hdr_lptr);
	
		/* Go through the list removing and destroying each element.*/
		for (hdr_idx = 0; hdr_idx < headers_count; hdr_idx++)
			{
			switch (next_hdr)
				{
				case IpC_Procotol_Mobility_Ext_Hdr:
					/* Access the mobility header in the list of	*/
					/* extension headers.							*/
					mob_hdr_info_ptr = (Ipv6T_Mobility_Hdr_Info *) op_prg_list_remove (ext_hdr_lptr, OPC_LISTPOS_HEAD);

					/* Get the next header type.					*/
					next_hdr = 	mob_hdr_info_ptr->next_hdr;		

					/* Destroy the mobility header.					*/
					ipv6_mobility_header_destroy (&mob_hdr_info_ptr);
				break;
				case IpC_Procotol_Routing_Ext_Hdr:
					/* Access the routing header in the list of		*/
					/* extension headers.							*/
					route_hdr_info_ptr = (Ipv6T_Routing_Hdr_Info *) op_prg_list_remove (ext_hdr_lptr, OPC_LISTPOS_HEAD);

					/* Get the next header type.					*/
					next_hdr = 	route_hdr_info_ptr->next_hdr;		
			
					/*  Destroy the routing header structure.		*/		
					ipv6_routing_header_destroy (&route_hdr_info_ptr);
				break;
				case IpC_Procotol_Destination_Ext_Hdr:
					/* Access the destination header in the list of	*/
					/* extension headers.							*/
					dest_hdr_info_ptr = (Ipv6T_Destination_Hdr_Info *) op_prg_list_remove (ext_hdr_lptr, OPC_LISTPOS_HEAD);
			
					/* Get the next header type.					*/				
					next_hdr = 	dest_hdr_info_ptr->next_hdr;		
	
					/* Desrtroy the detination extension header.	*/		
					ipv6_destination_header_destroy (&dest_hdr_info_ptr);
				break;
				}
			}

		/* Deallocate the list.										*/
		op_prg_mem_free (ext_hdr_lptr);

		/* Deallocate the extension header info structure and set	*/
		/* the pointer to OPC_NIL.									*/	
		op_prg_mem_free (pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr);
		pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr = OPC_NIL;
		}
	else
		{
		/* There are more copies of this extension headers 			*/
		/* information, just decrease the copy counter and deattach	*/
		/* the shared memory for the current IP data fields.		*/
		pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr->copy_counter = pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr->copy_counter - 1;

		/* Make sure the extension header info pointer is set to 	*/
		/* NIL. This indicates that no extension headers are 		*/
		/* included in an IPv6 packet.								*/
		pk_fdstruct_ptr->ipv6_extension_hdr_info_ptr = OPC_NIL;
		}
	
	FOUT;
	}

void
ip_dgram_fields_pkprint (void* pk_fd_void_ptr, Prg_List* output_list)
	{
	char				temp_str[128];
	char				ip_address[INETC_ADDR_STR_LEN];
	char*				alloc_str;
	const char*			temp_alloc_str = OPC_NIL;
	char				protocol_name[64];
	InetT_Addr_Family	addr_family;
	IpT_Dgram_Fields* pk_fd_ptr;
	const int			addr_lengths [] = {32, 128, 0, 0};
	int 				headers_count, hdr_idx;
	int					next_hdr;
	Ipv6T_Mobility_Hdr_Info*	mob_hdr_info_ptr;
	Ipv6T_Routing_Hdr_Info*		route_hdr_info_ptr;
	Ipv6T_Destination_Hdr_Info* dest_hdr_info_ptr;	

	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (ip_dgram_fields_pkprint (pk_fd_ptr, output_list));

	/* Cast the void pointer									*/
	pk_fd_ptr = (IpT_Dgram_Fields*) pk_fd_void_ptr;
	
	/* Find out whether we are dealing with an IPv4 or an IPv6	*/
	/* packet.													*/
	addr_family = inet_address_family_get (&(pk_fd_ptr->dest_addr));

	if (InetC_Addr_Family_v4 == addr_family)
		{
		sprintf(temp_str, "      version           int         %-12d    (4)", 4);
		}
	else
		{
		sprintf(temp_str, "      version           int         %-12d    (4)", 6);
		}
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      orig_len          int         " OPC_PACKET_SIZE_FMT "    (16)", pk_fd_ptr->orig_len);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      ident             int         %-12d    (16)", pk_fd_ptr->ident);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	if (InetC_Addr_Family_v4 == addr_family)
		{
		sprintf(temp_str, "      frag_len          int         " OPC_PACKET_SIZE_FMT "    (13)", pk_fd_ptr->frag_len);
		}
	else
		{
		sprintf(temp_str, "      payload_length    int         " OPC_PACKET_SIZE_FMT "    (13)", pk_fd_ptr->frag_len);
		}
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	if (InetC_Addr_Family_v4 == addr_family)
		{
		sprintf(temp_str, "      ttl               int         %-12d    (8)", pk_fd_ptr->ttl);
		}
	else
		{
		sprintf(temp_str, "      hop limit         int         %-12d    (8)", pk_fd_ptr->ttl);
		}
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	inet_address_print(ip_address, pk_fd_ptr->src_addr);
	sprintf(temp_str, "      src_addr          ip_addr     %-15s (%d)", ip_address, addr_lengths [addr_family]);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	inet_address_print(ip_address, pk_fd_ptr->dest_addr);
	sprintf(temp_str, "      dest_addr         ip_addr     %-15s (%d)", ip_address, addr_lengths [addr_family]);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	temp_alloc_str = ip_higher_layer_proto_name_find (pk_fd_ptr->protocol);
	if (temp_alloc_str == OPC_NIL)
		{
		sprintf(protocol_name, "%d \"%s\"", pk_fd_ptr->protocol, "Unspecified Protocol Type");
		}
	else
		{
		sprintf(protocol_name, "%d \"%s\"", pk_fd_ptr->protocol, temp_alloc_str);
		}

	if (InetC_Addr_Family_v4 == addr_family)
		{
		sprintf(temp_str, "      protocol          int         %-15s (8)", protocol_name);
		}
	else
		{
		sprintf(temp_str, "      next header       int         %-15s (8)", protocol_name);
		}
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
	
	sprintf(temp_str, "      frag              int         %-12d    (0)", pk_fd_ptr->frag);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      offset            int         %-12d    (12)", pk_fd_ptr->offset);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	if (InetC_Addr_Family_v4 == addr_family)
		{
		sprintf(temp_str, "      tos               int         %-12d    (6)", pk_fd_ptr->tos);
		}
	else
		{
		sprintf(temp_str, "      traffic class     int         %-12d    (6)", pk_fd_ptr->tos);
		}
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      CE                int         %-12d    (1)", pk_fd_ptr->CE);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      ECT               int         %-12d    (1)", pk_fd_ptr->ECT);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	sprintf(temp_str, "      connection_class  int         %-12d    (0)", pk_fd_ptr->connection_class);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	if (pk_fd_ptr->src_internal_addr == IPC_FAST_ADDR_INVALID)
		strcpy(temp_str, "      src_internal_addr int         Unset           (0)");
	else
		sprintf(temp_str, "      src_internal_addr int         %-12d    (0)", pk_fd_ptr->src_internal_addr);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	if (pk_fd_ptr->dest_internal_addr == IPC_FAST_ADDR_INVALID)
		strcpy(temp_str, "      dest_internal_add int         Unset           (0)");
	else
		sprintf(temp_str, "      dest_internal_add int         %-12d    (0)", pk_fd_ptr->dest_internal_addr);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	if (pk_fd_ptr->compression_method == IpC_No_Compression)
		strcpy(temp_str, "      comp_method       comp_info   Not Used        (0)");
	else if (pk_fd_ptr->compression_method == IpC_TCPIP_Header_Comp)
		strcpy(temp_str, "      comp_method       comp_info   TCP/IP Header   (0)");
	else if (pk_fd_ptr->compression_method == IpC_Per_Interface_Comp)
		strcpy(temp_str, "      comp_method       comp_info   Per-Interface   (0)");
	else if (pk_fd_ptr->compression_method == IpC_Per_Virtual_Circuit_Comp)
		strcpy(temp_str, "      comp_method       comp_info   Per-Virtual C.  (0)");
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
									  		 
	sprintf(temp_str, "      original_size     int         " OPC_PACKET_SIZE_FMT "    (0)", pk_fd_ptr->original_size);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	strcpy(temp_str, "      Other fields take up the remaining 23 bits.");
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
	if (inet_address_valid (pk_fd_ptr->tunnel_end_addr))
		{
		inet_address_print(ip_address, pk_fd_ptr->tunnel_end_addr);
		sprintf(temp_str, "      tunnel_end_addr   ip_addr     %-15s (32)", ip_address);
		PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

		inet_address_print(ip_address, pk_fd_ptr->net_addr_tunneled);
		sprintf(temp_str, "      net_addr_tunneled ip_addr     %-15s (32)", ip_address);
		PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
		}

	/* If this is an Ipv6 packet check for Extension Headers information.*/	
	if (InetC_Addr_Family_v6 == addr_family)
		{
		/* Check for extension headers.									*/
		if (ipv6_extension_header_exists(pk_fd_ptr))
			{
			/* Set the type for the first extension header.				*/	
			next_hdr = pk_fd_ptr->protocol;

			/* Obtain the number of extension headers contained in the 	*/
			/* list.													*/
			headers_count = op_prg_list_size (ipv6_extension_header_list_get (pk_fd_ptr));

			if (headers_count > 0)
				{
				sprintf (temp_str, "    IPv6 Extension Headers");
				PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
				}	
	
			/* Go through the list printing each element.*/
			for (hdr_idx = 0; hdr_idx < headers_count; hdr_idx++)
				{
				switch (next_hdr)
					{
					case IpC_Procotol_Mobility_Ext_Hdr:
						/* Access the mobility header in the list of	*/
						/* extension headers.							*/
						mob_hdr_info_ptr = (Ipv6T_Mobility_Hdr_Info *) op_prg_list_access (ipv6_extension_header_list_get (pk_fd_ptr), hdr_idx);

						sprintf (temp_str, "      Mobility Extension Header:   [%s] (%d)", mobility_msg_name_tbl [mob_hdr_info_ptr->mh_type], mobility_msg_size_in_bits [mob_hdr_info_ptr->mh_type]);
						PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
					
						/* Get the next header type.					*/
						next_hdr = 	mob_hdr_info_ptr->next_hdr;		
					break;
					case IpC_Procotol_Routing_Ext_Hdr:
						/* Access the routing header in the list of		*/
						/* extension headers.							*/
						route_hdr_info_ptr = (Ipv6T_Routing_Hdr_Info *) op_prg_list_access (ipv6_extension_header_list_get (pk_fd_ptr), hdr_idx);

						inet_address_print(ip_address, route_hdr_info_ptr->home_address);

						sprintf (temp_str, "      Routing Extension Header:     [Home Address %s] (192)", ip_address);
						PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

						/* Get the next header type.					*/
						next_hdr = 	route_hdr_info_ptr->next_hdr;		
			
					break;
					case IpC_Procotol_Destination_Ext_Hdr:
						/* Access the destination header in the list of	*/
						/* extension headers.							*/
						dest_hdr_info_ptr = (Ipv6T_Destination_Hdr_Info *) op_prg_list_access (ipv6_extension_header_list_get (pk_fd_ptr), hdr_idx);
			
						inet_address_print(ip_address, dest_hdr_info_ptr->home_address);

						sprintf (temp_str, "      Destination Extension Header: [Home Address %s] (144)", ip_address);
						PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
					
						/* Get the next header type.					*/				
						next_hdr = 	dest_hdr_info_ptr->next_hdr;		
					break;
					}
				}				
			}
		
		}
			
	FOUT;
	}

IpT_Ipv6_Extension_Headers_Data*
ip_dgram_extension_header_struct_create (void)
    {
    IpT_Ipv6_Extension_Headers_Data*   pk_extension_header_struct_ptr;
		
    /** Allocate memory for extension headers structure and 		**/
	/** initialize all components of the data structure. "Pooled"	**/
	/** memory is used to allocate IPv6 datagram extension headers	**/
	/** data structure allocation block since they are frequently 	**/
	/** created and destroyed.                                      **/
    FIN (ip_dgram_extension_header_struct_create ());

	/* Allocate memory for the extension headers structure.			*/
    pk_extension_header_struct_ptr = (IpT_Ipv6_Extension_Headers_Data *) op_prg_pmo_alloc (ip_dgram_extension_headers_info_pmh);
	if (pk_extension_header_struct_ptr == OPC_NIL)
		{
		op_sim_end ("Error in IP datagram support code", 
					"Unable to allocate memory for IPv6 datagram extension headers.",
					OPC_NIL, OPC_NIL);
		}

    /*  Initialize all fields of the packet extension headers data 	*/
	/* structure   													*/
    pk_extension_header_struct_ptr->headers_lptr	= op_prg_list_create ();
	pk_extension_header_struct_ptr->copy_counter	= 0;
   
    FRET (pk_extension_header_struct_ptr);
    }  

IpT_Dgram_Options*
ip_dgram_options_struct_create ()
    {
    IpT_Dgram_Options*          pk_options_struct_ptr;
		
    /** Allocate memory for packet options structure and initialize **/
    /** all components of the data structure. "Pooled" memory is    **/
    /** used to allocate ip datagram options data structure			**/
    /** allocation block since they are frequently created          **/
    /** and destroyed.                                              **/
    FIN (ip_dgram_options_struct_create ());

    pk_options_struct_ptr = (IpT_Dgram_Options *) op_prg_pmo_alloc (ip_dgram_options_struct_pmh);
	if (pk_options_struct_ptr == OPC_NIL)
		{
		op_sim_end ("Error in IP datagram support code", 
					"Unable to allocate memory for IP datagram options.",
					OPC_NIL, OPC_NIL);
		}

    /*  Initialize all fields of the packet options data structure   */
    pk_options_struct_ptr->type            = IpC_Option_Unspec;
    pk_options_struct_ptr->length          = 0;
    pk_options_struct_ptr->route_data_lptr = op_prg_list_create ();
   
    FRET (pk_options_struct_ptr);
    }  

IpT_Dgram_Options*
ip_dgram_options_struct_copy (IpT_Dgram_Options* pk_options_ptr)
    {
    IpT_Dgram_Options*  copy_pk_options_ptr;
	int					i;
	IpT_Icmp_Ping_Data*	ith_ping_data_ptr;
	IpT_Icmp_Ping_Data*	copy_ping_data_ptr;
    
	/**  Copy the packet options structure.	**/
    FIN (ip_dgram_options_struct_copy (pk_options_ptr));
 
    /*  Allocate memory for packet options structure and copy it.		*/
    copy_pk_options_ptr = (IpT_Dgram_Options *) op_prg_pmo_alloc (ip_dgram_options_struct_pmh);
	if (copy_pk_options_ptr == OPC_NIL)
		{
		op_sim_end ("Error in IP datagram support code", 
					"Unable to allocate memory for copying IP datagram options.",
					OPC_NIL, OPC_NIL);
		}

    op_prg_mem_copy (pk_options_ptr, copy_pk_options_ptr, sizeof(IpT_Dgram_Options));

	/* Deep copy of the option record router list data structure */
	copy_pk_options_ptr->route_data_lptr = op_prg_list_create ();
	for (i = 0; i < op_prg_list_size (pk_options_ptr->route_data_lptr); i++)
		{
		ith_ping_data_ptr = (IpT_Icmp_Ping_Data*) op_prg_list_access (pk_options_ptr->route_data_lptr, i);

		/* Do a deep copy.										*/
		copy_ping_data_ptr = ip_icmp_ping_data_copy (ith_ping_data_ptr);

		/* Insert the copy into the list.						*/
		op_prg_list_insert (copy_pk_options_ptr->route_data_lptr,
			copy_ping_data_ptr, OPC_LISTPOS_TAIL);
		}

    FRET (copy_pk_options_ptr);
    }
 
void
ip_dgram_options_struct_destroy (IpT_Dgram_Options* pk_options_struct_ptr)
    {
	IpT_Icmp_Ping_Data*		ith_ping_data_ptr;
	int						i, list_size;

    /**  Deallocate the packet structure memory.	**/
    FIN (ip_dgram_options_struct_destroy (pk_options_struct_ptr));

	/* Loop through the list and free each element	*/
	list_size = op_prg_list_size (pk_options_struct_ptr->route_data_lptr);

	for (i = 0; i < list_size; i++)
		{
		ith_ping_data_ptr = (IpT_Icmp_Ping_Data*) op_prg_list_remove
			(pk_options_struct_ptr->route_data_lptr, OPC_LISTPOS_HEAD);
		ip_rte_icmp_ping_data_destroy (ith_ping_data_ptr);
		}

	/* Free the memory allocated to the list itself */
	op_prg_mem_free (pk_options_struct_ptr->route_data_lptr);
    
    /* Free the options structure 					*/
	op_prg_mem_free (pk_options_struct_ptr);
    
    FOUT;
    }


void
ip_dgram_options_pkprint (void* pk_options_void_ptr, Prg_List* output_list)
	{
	int				i;
	char			temp_str [128];
	char			ip_address [INETC_ADDR_STR_LEN];
	char*			alloc_str;
	char			option_name [64];
	char			node_name [256];
	IpT_Icmp_Ping_Data*	ith_ping_data_ptr;
	IpT_Dgram_Options* pk_options_ptr;
	
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "options" structure into a	**/
	/** printed list.											**/
	FIN (ip_dgram_options_pkprint (pk_options_ptr, output_list));
	
	pk_options_ptr = (IpT_Dgram_Options*) pk_options_void_ptr;
	
	alloc_str = ip_dgram_option_name_find (pk_options_ptr->type);
	sprintf (option_name, "%d \"%s\"", pk_options_ptr->type, alloc_str);
	op_prg_mem_free (alloc_str);
	sprintf (temp_str, "      type              int         %-15s (8)", option_name);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
	
	sprintf (temp_str, "      length            int         %-12d    (8)", pk_options_ptr->length);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)

	/* Insert each route in the list to be printed.	*/
	for (i = 0; i < pk_options_ptr->length; i++)
		{
		/* Print a header to indicate that a list	*/
		/* of routes is being printed.				*/
		if (i == 0)
			{
			strcpy (temp_str, "      List of IP interfaces traversed:");
			PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
			}

		/* Access the i_th IP interface address.	*/
		ith_ping_data_ptr = (IpT_Icmp_Ping_Data *) op_prg_list_access (pk_options_ptr->route_data_lptr, i);

		/* Get the IP Address in a printable form.	*/
		inet_address_print (ip_address, ith_ping_data_ptr->ip_address);

		/* Obtain the node name to which this address belongs.	*/
		ipnl_inet_addr_to_nodename (ith_ping_data_ptr->ip_address, node_name);

		/* Insert this information in the output list.	*/
		sprintf (temp_str, "        %d.  %s (%s) %f", i+1, ip_address, node_name,
			ith_ping_data_ptr->current_entry_time);
		PKPRINT_STRING_INSERT (alloc_str, temp_str, output_list)
		}

	FOUT;
	}

char*
ip_dgram_option_name_find (IpT_Option_Type option_type)
	{
	char*		option_name;	

	/** This function returns the option name, when given the	**/
	/** option type.  This function allocates the memory for	**/
	/** the string, and the calling process is responsible for	**/
	/** freeing this memory.									**/
	FIN (ip_dgram_option_name_find (option_type));

	switch (option_type)
		{
		case IpC_Option_Record_Route:
			{
			option_name = (char*) op_prg_mem_alloc (3 * sizeof (char));
			strcpy (option_name, "RR");
			break;
			}

		default:
			{
			option_name = (char*) op_prg_mem_alloc (7 * sizeof (char));
			strcpy (option_name, "Unspec");
			break;
			}
		}

	FRET (option_name);
	}

IpT_Icmp_Ping_Data*	
ip_icmp_ping_data_copy (IpT_Icmp_Ping_Data* orig_ping_data_ptr)
	{
	IpT_Icmp_Ping_Data*		copy_ping_data_ptr;

	/** Performs a deep copy of the given ping data structure.	**/

	FIN (ip_icmp_ping_data_copy (orig_ping_data_ptr));

	/* Allocate enough memory to hold a copy of this information*/
	copy_ping_data_ptr = (IpT_Icmp_Ping_Data*) op_prg_mem_alloc (sizeof (IpT_Icmp_Ping_Data));
	
	/* Make sure we use inet_address_copy to copy the address.	*/
	copy_ping_data_ptr->ip_address			= inet_address_copy (orig_ping_data_ptr->ip_address);
	copy_ping_data_ptr->current_entry_time	= orig_ping_data_ptr->current_entry_time;
	copy_ping_data_ptr->mpls_label			= orig_ping_data_ptr->mpls_label;
	copy_ping_data_ptr->mpls_exp			= orig_ping_data_ptr->mpls_exp;

	FRET (copy_ping_data_ptr);
	}

IpT_Rte_Ind_Ici_Fields*
ip_rte_ind_ici_fdstruct_create ()
	{
	IpT_Rte_Ind_Ici_Fields*          ici_fdstruct_ptr;

	/*  Allocate memory for ip_rte_ind ici field structure and 		*/
	/*  initialize all components of the data structure. "Pooled"   */
	/*  memory is used to allocate ip_rte_ind ici fields data       */
	/*  structure allocation block since they are frequently        */
	/*  created and destroyed.                                      */
	FIN (ip_rte_ind_ici_fdstruct_create ());

	/* Allocate memory for ip_rte_ind ici field structure.	*/
	ici_fdstruct_ptr = (IpT_Rte_Ind_Ici_Fields *) op_prg_pmo_alloc (ip_rte_ind_ici_fdstruct_pmh);
	if (ici_fdstruct_ptr == OPC_NIL)
		{
		op_sim_end ("Error in IP datagram support code", 
					"Unable to allocate memory for indication ICI fields.",
					OPC_NIL, OPC_NIL);
		}
	
	/*	Initialize all fields of ip_rte_ind ici.	*/
	ici_fdstruct_ptr->interface_received			= INETC_ADDRESS_INVALID;
	ici_fdstruct_ptr->major_port_received			= -1;	/* The interface number on which a	*/
															/* packet is recieved.				*/
	ici_fdstruct_ptr->intf_recvd_index				= -1;
	ici_fdstruct_ptr->slot_index					= -1;
	ici_fdstruct_ptr->processed						= 0;
	ici_fdstruct_ptr->dest_addr						= INETC_ADDRESS_INVALID;
	ici_fdstruct_ptr->next_addr						= INETC_ADDRESS_INVALID;
	ici_fdstruct_ptr->outstrm						= -1;
	ici_fdstruct_ptr->outslot						= -1;
	ici_fdstruct_ptr->mtu							= -1;
	ici_fdstruct_ptr->multicast_major_port			= IPC_MCAST_MAJOR_PORT_INVALID;
 	ici_fdstruct_ptr->instrm						= 1;
 	ici_fdstruct_ptr->interface_type       			= 0;
  	ici_fdstruct_ptr->pkt_dest_type        			= 1;
  	ici_fdstruct_ptr->pkt_insertion_time   			= 0;
  	ici_fdstruct_ptr->iface_load           			= 0;
  	ici_fdstruct_ptr->iface_speed          			= 0;
  	ici_fdstruct_ptr->iface_reliability    			= 1.0;
  	ici_fdstruct_ptr->output_mtu           			= -1;
  	ici_fdstruct_ptr->broadcast            			= 0;
  	ici_fdstruct_ptr->higher_layer         			= 0;
  	ici_fdstruct_ptr->destroy_pkt          			= 0;
  	ici_fdstruct_ptr->output_intf_index    			= IPC_INTF_INDEX_INVALID;
	ici_fdstruct_ptr->output_subintf_index 			= IPC_SUBINTF_INDEX_INVALID;
  	ici_fdstruct_ptr->comp_decomp_delay    			= 0;
  	ici_fdstruct_ptr->decompress           			= 0;
  	ici_fdstruct_ptr->compressed_size      			= -1;
	ici_fdstruct_ptr->proxy_delay		   			= 0.0;

	/* ============= MANET ============ */
	ici_fdstruct_ptr->manet_redirect				= OPC_FALSE;
	
	/* =========== VPN delay ===== */
	ici_fdstruct_ptr->vpn_delay			   			= 0.0;
	ici_fdstruct_ptr->minor_port_received 			= -1;	/* The minor port on which a IP packet	*/
															/* is received from lower layer.		*/

	ici_fdstruct_ptr->multicast_minor_port	 		= -1;	/* The minor port on which a IP packet	*/
															/* is sent out of an interface.			*/
	ici_fdstruct_ptr->num_tracer_info				= 0;
	ici_fdstruct_ptr->tracer_info_array				= OPC_NIL;
	
	ici_fdstruct_ptr->drop_reason 					= OPC_NIL;

	/* ===============HSRP======================*/
	ici_fdstruct_ptr->virtual_ip_address 			= (IpT_Address) IPC_FAST_ADDR_INVALID;
	ici_fdstruct_ptr->virtual_mac_address 			= -1;
	
	/* ==========Firewall Filters===============*/
	ici_fdstruct_ptr->rte_map_set_info.forwarding_class = OPC_NIL;
	ici_fdstruct_ptr->rte_map_set_info.loss_priority    = IpC_Dgram_Loss_Priority_Unset;
	ici_fdstruct_ptr->rte_map_set_info.policer_name     = OPC_NIL;
	ici_fdstruct_ptr->rte_map_set_info.queue_number     = -1; 

	/* ===============MPLS======================*/
	ici_fdstruct_ptr->mpls_fec_name                 = OPC_NIL;

	FRET (ici_fdstruct_ptr);
	}


IpT_Rte_Ind_Ici_Fields*
ip_rte_ind_ici_fdstruct_copy (IpT_Rte_Ind_Ici_Fields* orig_ici_fdstruct_ptr)
	{
	IpT_Rte_Ind_Ici_Fields*          copy_ici_fdstruct_ptr;
	int								i;

	/** Do a deep copy of all the fields in the original**/
	/** structure into the new structure.				**/

	FIN (ip_rte_ind_ici_fdstruct_copy (orig_ici_fdstruct_ptr));

	/* Allocate memory for ip_rte_ind ici field structure.	*/
	copy_ici_fdstruct_ptr = (IpT_Rte_Ind_Ici_Fields *) op_prg_pmo_alloc (ip_rte_ind_ici_fdstruct_pmh);
	if (copy_ici_fdstruct_ptr == OPC_NIL)
		{
		op_sim_end ("Error in IP datagram support code", 
					"Unable to allocate memory for indication ICI fields.",
					OPC_NIL, OPC_NIL);
		}
	
	/* First copy the entire structure.					*/
	*copy_ici_fdstruct_ptr = *orig_ici_fdstruct_ptr;

	/* Copy the tracer_info_array if used.				*/
	if (0 != orig_ici_fdstruct_ptr->num_tracer_info)
		{
		copy_ici_fdstruct_ptr->tracer_info_array = (IpT_Tracer_Info*)
			op_prg_mem_alloc (orig_ici_fdstruct_ptr->num_tracer_info * sizeof (IpT_Tracer_Info));
		op_prg_mem_copy (copy_ici_fdstruct_ptr->tracer_info_array,
			orig_ici_fdstruct_ptr->tracer_info_array,
			orig_ici_fdstruct_ptr->num_tracer_info * sizeof (IpT_Tracer_Info));

		/* Do a deep copy of the IP addresses			*/
		for (i = 0; i < orig_ici_fdstruct_ptr->num_tracer_info; i++)
			{
			copy_ici_fdstruct_ptr->tracer_info_array [i].next_addr =
				inet_address_copy (orig_ici_fdstruct_ptr->tracer_info_array [i].next_addr);
			}
		}

	if (orig_ici_fdstruct_ptr->drop_reason != OPC_NIL)
		{
		copy_ici_fdstruct_ptr->drop_reason = prg_string_copy (orig_ici_fdstruct_ptr->drop_reason);
		}

	/* Copy the address fields.							*/
	copy_ici_fdstruct_ptr->dest_addr = inet_address_copy (orig_ici_fdstruct_ptr->dest_addr);
	copy_ici_fdstruct_ptr->next_addr = inet_address_copy (orig_ici_fdstruct_ptr->next_addr);
	copy_ici_fdstruct_ptr->interface_received = inet_address_copy (orig_ici_fdstruct_ptr->interface_received);

	/* Copy the MPLS FEC name */
	if (orig_ici_fdstruct_ptr->mpls_fec_name)
	   copy_ici_fdstruct_ptr->mpls_fec_name = prg_string_copy (orig_ici_fdstruct_ptr->mpls_fec_name);

	FRET (copy_ici_fdstruct_ptr);
	}

void
ip_rte_ind_ici_fdstruct_destroy (IpT_Rte_Ind_Ici_Fields* ici_fdstruct_ptr)
	{
	int					i;

	/*	Deallocate the memory for ip_rte_ind ici fields.	*/
	FIN (ip_rte_ind_ici_fdstruct_destroy (ici_fdstruct_ptr));

	/* Free the memory allocated to the IP addresses	*/
	/* Free the memory allocated to the tracer info		*/
	/* structure.										*/
	if (OPC_NIL != ici_fdstruct_ptr->tracer_info_array)
		{
		for (i = 0; i < ici_fdstruct_ptr->num_tracer_info; i++)
			{
			inet_address_destroy (ici_fdstruct_ptr->tracer_info_array [i].next_addr);
			}
		op_prg_mem_free (ici_fdstruct_ptr->tracer_info_array);
		}

	/* Free the name of the MPLS FEC, if any */
	if ((ici_fdstruct_ptr->mpls_redirect == OPC_TRUE) 
		&& (ici_fdstruct_ptr->mpls_fec_name != OPC_NIL))
		{
		op_prg_mem_free (ici_fdstruct_ptr->mpls_fec_name); 
		}	
	
	/* Free the memory allocated to the address fields.		*/
	inet_address_destroy (ici_fdstruct_ptr->dest_addr);
	inet_address_destroy (ici_fdstruct_ptr->next_addr);
	inet_address_destroy (ici_fdstruct_ptr->interface_received);

	if (ici_fdstruct_ptr->drop_reason != OPC_NIL)
		{
		op_prg_mem_free (ici_fdstruct_ptr->drop_reason);
		}

	op_prg_mem_free (ici_fdstruct_ptr);

	FOUT;
	}

void
ip_rte_ind_ici_fields_set (Ici* ip_rte_ind_ici_ptr, IpT_Rte_Ind_Ici_Fields* ici_fdstruct_ptr)
	{
	/** Set the rte_info_fields field of the an ip_rte_ind_v4 ICI	**/
	/** Simultaneously set the rte_map_set_info field also.			**/

	FIN (ip_rte_ind_ici_fields_set (ip_rte_ind_ici_ptr, ici_fdstruct_ptr));

	/* Set the rte_info_fields field.								*/
	op_ici_attr_set_ptr (ip_rte_ind_ici_ptr, "rte_info_fields", ici_fdstruct_ptr);

	/* Set the rte_map_set_info field to a pointer to the			*/
	/* rte_map_set_info field of the above structure.				*/
	op_ici_attr_set_ptr (ip_rte_ind_ici_ptr, "rte_map_set_info", &(ici_fdstruct_ptr->rte_map_set_info));

	FOUT;
	}

IpT_Dgram_Rte_Map_Set_Info*
ip_dgram_rte_map_set_info_create (void)
	{
	IpT_Dgram_Rte_Map_Set_Info* 	ip_dgram_rte_map_set_info_ptr;

	/** Allocate memory for a IpT_Dgram_Rte_Map_Set_Info structure	**/
	/** with default values.										**/

	FIN (ip_dgram_rte_map_set_info_create (void));

	/* Allocate enough memory for the structure.					*/
	ip_dgram_rte_map_set_info_ptr = ip_dgram_rte_map_set_info_mem_alloc ();

	/* Initialize all fields to their default values.				*/
	ip_dgram_rte_map_set_info_ptr->forwarding_class = OPC_NIL;
	ip_dgram_rte_map_set_info_ptr->loss_priority    = IpC_Dgram_Loss_Priority_Unset;
	ip_dgram_rte_map_set_info_ptr->policer_name     = OPC_NIL;
	ip_dgram_rte_map_set_info_ptr->queue_number     = -1; 

	/* Return.														*/
	FRET (ip_dgram_rte_map_set_info_ptr);
	}
	
IpT_Dgram_Rte_Map_Set_Info*
ip_dgram_rte_map_set_info_copy (IpT_Dgram_Rte_Map_Set_Info* orig_dgram_rte_map_set_info_ptr)
	{
	IpT_Dgram_Rte_Map_Set_Info* 	ip_dgram_rte_map_set_info_ptr;

	/** Create a copy of the given structure.						**/

	FIN (ip_dgram_rte_map_set_info_copy (void));

	/* If none of the fields have been modified from their default	*/
	/* values, return NIL.											*/
	if ((OPC_NIL == orig_dgram_rte_map_set_info_ptr->forwarding_class) &&
		(OPC_NIL == orig_dgram_rte_map_set_info_ptr->policer_name) &&
		(IpC_Dgram_Loss_Priority_Unset == orig_dgram_rte_map_set_info_ptr->loss_priority) &&
		(orig_dgram_rte_map_set_info_ptr->queue_number < 0))
		{
		FRET (OPC_NIL);
		}

	/* Allocate enough memory for the structure.					*/
	ip_dgram_rte_map_set_info_ptr = ip_dgram_rte_map_set_info_mem_alloc ();

	/* Copy the contents.											*/
	*ip_dgram_rte_map_set_info_ptr = *orig_dgram_rte_map_set_info_ptr;

	/* Return.														*/
	FRET (ip_dgram_rte_map_set_info_ptr);
	}

void 
ip_dgram_sup_ipv6_extension_hdr_size_add (Packet** pkpptr, IpT_Dgram_Fields** pk_fd_pptr, int ext_hdr_type, int forced_size)
	{
	int				ip_hdr_size, old_size, new_size;
	int				ext_hdr_size;
	char			str1 [256];
	
	/** This function increase the IPv6 header field in	**/
	/** order to model the size of the corresponding 	**/
	/** extension header.								**/
	FIN (ipv6_sup_extension_hdr_size_add (Packet** pkpptr, IpT_Dgram_Fields** pk_fd_pptr, int ext_hdr_type));
	
	/* Print debug trace messages.						*/
	if (op_prg_odb_ltrace_active ("ipv6_ext_size"))
		{
		old_size = (int) op_pk_total_size_get (* pkpptr);
		}
	
	/* Select the size of the extension header.			*/
	switch (ext_hdr_type)
		{
		case IpC_Procotol_Routing_Ext_Hdr:
			ext_hdr_size = 192; /*bits*/
		break;
		case IpC_Procotol_Destination_Ext_Hdr:
			ext_hdr_size = 144; /*bits*/
		break;
		case IpC_Procotol_Mobility_Ext_Hdr:
			ext_hdr_size = forced_size; /*bits*/
		break;
		}
		
	/* Get the current size of the field.				*/
	ip_hdr_size = (int) op_pk_fd_size ((*pkpptr), ip_dgram_fields_index);
	
	/* Increase the fields size adding the extension	*/
	/* header size.										*/
	ip_hdr_size = ip_hdr_size + ext_hdr_size;

	/* Set the new packet size.							*/
	op_pk_fd_set ((*pkpptr), ip_dgram_fields_index, OPC_FIELD_TYPE_STRUCT,
		(*pk_fd_pptr), ip_hdr_size, ip_dgram_fdstruct_copy, ip_dgram_fdstruct_destroy,
		sizeof (IpT_Dgram_Fields));

	/* Print debug trace messages.						*/
	if (op_prg_odb_ltrace_active ("ipv6_ext_size"))
		{
		/* Get the current size of the field.			*/
		new_size = (int) op_pk_total_size_get (* pkpptr);
		
		sprintf (str1, " OLD_PKT_SIZE(%d), NEW_PKT_SIZE(%d)", old_size, new_size);
		op_prg_odb_print_major ("IPv6. Adding extension header size:", str1, OPC_NIL);
		}
	
	FOUT;
	}

InetT_Addr_Family
ip_dgram_hdr_version_get (IpT_Dgram_Fields*	hdr_ptr)
	{
	/** Given a valid IP datagram header, determine if it is 	**/
	/** a v4 packet or a v6 packet. It is enough if we look at	**/
	/** either the source or the destination because a valid	**/
	/** IP datagram cannot have a mix of addr families.			**/
	/**															**/
	/** Note: This function cannot be replaced by a macro 		**/
	/** because it is a part of another macro where it accepts	**/
	/** a function as its argument. 							**/
	FIN (ip_dgram_hdr_version_get ());
	
	FRET (inet_address_family_get (&(hdr_ptr->dest_addr)));
	}
