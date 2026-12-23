/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ipv6_extension_headers_sup.ex.c (32129 bytes, 820 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ipv6_extension_headers_sup.ex.c		*/
/* Support routines for processing of 	*/
/* IPv6 mobility headers used by MIPv6.	*/

/****************************************/
/*      Copyright (c) 2004-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*          Bethesda, MD, U.S.A.        */
/*       All Rights Reserved.           */
/****************************************/

#include <ip_rte_support.h>
#include <ip_dgram_sup.h>
#include <mipv6_signaling_sup.h>
#include <mipv6_support.h>
#include <ip_higher_layer_proto_reg_sup.h>
#include <ipv6_extension_headers_sup.h>

/* This global array defines the size for the different 		*/
/* mobility header messages used for MIPv6. The sizes are in 	*/
/* bits and correspond to the messages in the order they are 	*/
/* specified in Mipv6T_Mobity_Hdr_Type. It is assumed that no	*/
/* mobility options are present on any of the messages.			*/
int	mobility_msg_size_in_bits [MIPV6C_MOB_MSG_COUNT] = { 64, 128, 128, 192, 192, 128, 128, 192 };

/* This global array contains the names for the various 		*/
/* mobility header messages used for MIPv6. The names order		*/
/* correspond to the same order they specified in 				*/
/* Mipv6T_Mobity_Hdr_Type. 										*/
char mobility_msg_name_tbl [MIPV6C_MOB_MSG_COUNT][32] = {  	"Binding Ref Request", "Home Test Init", "Care-of Test Init", 
															"Home Test", "Care-of Test", "Binding Update",
															"Binding Acknowledgement", "Binding Error" };

/* Variables defined for Pooled Memory allocation for IPv6 		*/
/* extension headers.											*/

/* Mobility extension header pool memory.						*/
static Pmohandle        ipv6_mobility_hdr_struct_pmh;

/* Routing extension header pool memory.						*/
static Pmohandle        ipv6_routing_hdr_struct_pmh;

/* Destination extension header pool memory.					*/
static Pmohandle        ipv6_destination_hdr_struct_pmh;


/*** 		Function definition.							***/

void 
ipv6_extension_header_package_init (void)
	{
	static Boolean extension_headers_initialized = OPC_FALSE;
	
	/** Initializes the PMO memory used by extension headers.	**/
	/** Currenlty just used for MIPv6.							**/
	FIN (ipv6_extension_header_package_init (void));
	
	/* Check if the package is already initialized.				*/
	if (!extension_headers_initialized)
		{
		/* Initialize the pool memory object handle for the		*/
		/* mobility extension header  structure.				*/
		ipv6_mobility_hdr_struct_pmh = op_prg_pmo_define ("IPv6 mobility extension header", 
											sizeof (Ipv6T_Mobility_Hdr_Info), 64);

		/* Initialize the pool memory object handle for the		*/
		/* routing  extension header  structure.				*/
		ipv6_routing_hdr_struct_pmh = op_prg_pmo_define ("IPv6 routing extension header", 
											sizeof (Ipv6T_Routing_Hdr_Info), 64);

		/* Initialize the pool memory object handle for the		*/
		/* destination extension header  structure.				*/
		ipv6_destination_hdr_struct_pmh = op_prg_pmo_define ("IPv6 destination extension header", 
											sizeof (Ipv6T_Destination_Hdr_Info), 64);

		/* The package is initialized, set the flag 			*/
		/* accrodingly.											*/
		extension_headers_initialized = OPC_TRUE;
		}
	FOUT;
	}

Boolean
ipv6_protocol_is_extension_header (IpT_Protocol_Type protocol)
	{
	/** This function return OPC_TRUE if the protcol fields 	**/
	/** contains an IPv6 extension header protocol id. 			**/
	/** Currently the following IPv6 extension headers are 		**/
	/** detected:												**/
	/**				-Routing 									**/
	/**				-Destination 								**/
	/**				-Mobility 									**/	
	FIN (ipv6_protocol_is_extension_header (IpT_Protocol_Type protocol));
	
	/* Evaluate the protocol for extension headers.				*/ 
	FRET ((protocol == IpC_Procotol_Routing_Ext_Hdr) ||
		  (protocol == IpC_Procotol_Destination_Ext_Hdr) ||
		  		  (protocol == IpC_Procotol_Mobility_Ext_Hdr))
	}

int
ipv6_extension_header_list_size_get (IpT_Dgram_Fields* pk_fd_ptr)
	{
	/** Returns the number of extension headers contained	**/
	/** in the datagram packet fields. If no extension 		**/
	/** header information has been set at all a zero value	**/
	/** is retuned.											**/
	FIN (ipv6_extension_header_list_size_get (IpT_Dgram_Fields* pk_fd_ptr));

	/* If no extension headers have been set in this packet	*/
	/* return zero.											*/
	if (!ipv6_extension_header_exists (pk_fd_ptr))
		FRET (0);
	
	/* Return the number of extension headers contained in	*/
	/* the list.											*/
	FRET (op_prg_list_size (pk_fd_ptr->ipv6_extension_hdr_info_ptr->headers_lptr));
	}

Boolean
ipv6_extension_header_process (IpT_Rte_Module_Data* module_data_ptr, Packet **pkpptr, IpT_Dgram_Fields** pk_fd_pptr, IpT_Rte_Ind_Ici_Fields** intf_ici_fdstruct_pptr, Boolean from_tunnel)
	{
	int 			next_header;
	Boolean			send_to_ip 			= OPC_FALSE;
	Boolean			dest_header_rcvd	= OPC_FALSE;
	Boolean			route_header_rcvd	= OPC_FALSE;
	OpT_Packet_Size	pkt_size;
	
	/** This function will call the corresponding procedure in	**/
	/** order to handle the extension header included in the 	**/
	/** IPv6 packet.											**/
	/** Currently IPv6 extension support is just used by Mobile	**/
 	/** IPv6 model. Extension headers supported are:			**/
	/**  - Mobility Extension Header							**/
	/**  - Routing Extension Header	(type 2)					**/
	/**  - Destination Extension Header	(Home Address option)	**/
	/** This extension headers are spcified at 					**/
	/** draf-ietf-mobileip-ipv6-24.								**/
	FIN (ipv6_extension_header_process (IpT_Rte_Module_Data* module_data_ptr, Packet **pkpptr, IpT_Dgram_Fields** pk_fd_pptr, int instrm, Boolean from_tunnel));
	
	/* Verify that the protocol field is set to an extension	*/
	/* header value.											*/
	if (!ipv6_protocol_is_extension_header ((IpT_Protocol_Type)(*pk_fd_pptr)->protocol))
		{
		/* In this case return to the caller function for		*/
		/* further processing of the packet.					*/
		FRET (OPC_TRUE);
		}

	/* Read the (first) next header infomration. This is 		*/
	/* obtained from the protocol field for IPv4 compatibility.	*/
	next_header = (*pk_fd_pptr)->protocol;
	
	/* Evaluate the next header field, so the headers are 		*/
	/* proccessed. Look for headers in the order they MUST 		*/
	/* appear: 													*/
	/* 			1) Routing Header								*/
	/* 			2) Destintion Header							*/
	/* 			3) MIPv6 Mobility Header						*/
	
	/* Obtain the arriving packet size.							*/
	pkt_size = op_pk_total_size_get (*pkpptr);
	
	/* Check for a Routing Extension header.					*/
	if (next_header == IpC_Procotol_Routing_Ext_Hdr)
		{
		/* Process the header accordingly.						*/
		ipv6_routing_header_process (pk_fd_pptr);

		/* At this point the protocol value have the value 		*/
		/* contained in the next_hdr field of the routing header*/
		next_header = (*pk_fd_pptr)->protocol;		
		
		/* Record that a routing header was received.			*/
		route_header_rcvd = OPC_TRUE;
			
		/* After processing the packet will be sent to the IP 	*/
		/* module.												*/	
		send_to_ip = OPC_TRUE;
		}
	
	/* Check for a Destination Extension header.				*/
	if (next_header == IpC_Procotol_Destination_Ext_Hdr)
		{
		/* Process the header.									*/
		ipv6_destination_header_process (pk_fd_pptr);		
		
		/* At this point the protocol value have the value 		*/
		/* contained in the next_hdr field of the destination	*/
		/* header.												*/
		next_header = (*pk_fd_pptr)->protocol;
		
		/* Record that that a destination option was received.	*/
		dest_header_rcvd = OPC_TRUE;
		
		/* After processing the packet will be sent to the IP 	*/
		/* module.												*/	
		send_to_ip = OPC_TRUE;
		}
	
	/* If routing and/or destination headers were received 		*/
	/* update the route optimization traffic.					*/
	if (route_header_rcvd || dest_header_rcvd)
		{
		/* Update the statistics for the traffic received 		*/
		/* through 	route optimization.							*/
		mipv6_route_optimization_received_traffic_stat_update (module_data_ptr, (double) pkt_size);
		}
	
	/* If no extension headers are left destroy the list and 	*/
	/* set the list pointer to NIL.								*/
	if (ipv6_extension_header_exists((*pk_fd_pptr)) && ipv6_extension_header_list_size_get ((*pk_fd_pptr)) == 0)
		{
		/* Free the memory used by the extension header list if */
		/* this is the only copy of the packet. Otherwise 		*/
		/* deatach the extension headers without destroy them.	*/
		/* The ip_dgram_extension_headers_info_destroy() 		*/
		/* function takes care of all that.						*/
		ip_dgram_extension_headers_info_destroy ((*pk_fd_pptr));		
		}
			
	/* If the packet needs to be delivered back to IP and if it	*/
	/* does not contain a mobility message...					*/
	if (send_to_ip && (next_header != IpC_Procotol_Mobility_Ext_Hdr)) 	
		{
		/* Check if the packet came from a tunnel (this is 		*/
		/* indicated by the caller), and that a destination 	*/
		/* was received.										*/
		if (from_tunnel && dest_header_rcvd)
			{
			/* In this case return to the caller function for	*/
			/* further processing of the packet.				*/
			FRET (OPC_TRUE);
			}
		else
			{
			/* Return the packet back to IP.					*/
			op_pk_deliver (*pkpptr,  module_data_ptr->module_id, (*intf_ici_fdstruct_pptr)->instrm);
			}
		}

	/*  Check for a Mobility Extension header.					*/
	if (next_header == IpC_Procotol_Mobility_Ext_Hdr)
		{
		/*  Process the mobility header.						*/
		ipv6_mobility_header_process (module_data_ptr, *pkpptr, *intf_ici_fdstruct_pptr);
		
		/* A Mobility header MUST be the last one in the list.	*/
		/* No more extension headers or data payload is 		*/
		/* expected. Just return FALSE to indicate the caller 	*/
		/* that the datagram does not need any more processing.	*/

		FRET (OPC_FALSE);
		}
	
	/* The datagram does not require more processing, indicate 	*/
	/* that	 to the caller.										*/
	FRET (OPC_FALSE);
	}

void	
ipv6_mobility_header_process (IpT_Rte_Module_Data* module_data_ptr, Packet *pkptr, IpT_Rte_Ind_Ici_Fields* intf_ici_fdstruct_ptr)
	{
	/** This function will forward the datagram that contains	**/
	/** the mobility header message to the MIPv6 child processes**/
	/** in the current node.									**/
	/** Mobility messages will be then explicity handled by the **/
	/** MIPv6 processes.										**/
	FIN (ipv6_mobility_header_process (IpT_Rte_Module_Data* module_data_ptr, Packet *pkptr));
	
	/* Passing the packet to mipv6 manager.						*/	
	op_pro_invoke (module_data_ptr->mipv6_info_ptr->mipv6_prohandle, pkptr);
	
	FOUT;
	}

Ipv6T_Mobility_Hdr_Info*
ipv6_mobility_header_create (Mipv6T_Mobity_Hdr_Type mh_type)
	{
	Ipv6T_Mobility_Hdr_Info* tmp_mob_hdr_ptr;

	/** This function allocates the memory for the mobility		**/
	/** header structure. It sets its fields values based on	**/
	/** the mobility message type requested by the caller.		**/	
	FIN (ipv6_mobility_header_create (Ipv6T_Mobity_Hdr_Type mh_type));

	/* Allocating memory for the mobility header body.			*/
	tmp_mob_hdr_ptr = (Ipv6T_Mobility_Hdr_Info *) op_prg_pmo_alloc (ipv6_mobility_hdr_struct_pmh);
	
	/* Setting the mobility header type as specified by the 	*/
	/* caller.													*/	
	tmp_mob_hdr_ptr->mh_type = mh_type;
	
	/* Payload proto MUST be set as follows for all mobility	*/
	/* headers (draft-ietf-mobileip-ipv6-24).					*/
	tmp_mob_hdr_ptr->next_hdr = IpC_Protocol_Mipv6_Proto_None;
	
	/* Return the mobility header.								*/	
	FRET (tmp_mob_hdr_ptr);
	}

Ipv6T_Mobility_Hdr_Info*
ipv6_mobility_header_copy (Ipv6T_Mobility_Hdr_Info* src_mob_hdr_ptr)
	{
	Ipv6T_Mobility_Hdr_Info* copy_mob_hdr_ptr;

	/** This function copies the contents of the mobility header**/
	/** and returns a pointer to the copy.						**/
	FIN (ipv6_mobility_header_copy (Ipv6T_Mobility_Hdr_Info* src_mob_hdr_ptr));

	/* Allocating memory for the mobility header body.			*/
	copy_mob_hdr_ptr = (Ipv6T_Mobility_Hdr_Info *) op_prg_pmo_alloc (ipv6_mobility_hdr_struct_pmh);
	
	/* Copy all fields 											*/	
	copy_mob_hdr_ptr->next_hdr 		= src_mob_hdr_ptr->next_hdr;
	copy_mob_hdr_ptr->mh_type 		= src_mob_hdr_ptr->mh_type;

	/* Copy the mobility message fields according to the 		*/
	/* message type.											*/
	switch (src_mob_hdr_ptr->mh_type)
		{
		case Mipv6C_Bind_Update:
			/* Copy the binding update message.					*/
			copy_mob_hdr_ptr->msg_data.bind_update.seq			= src_mob_hdr_ptr->msg_data.bind_update.seq;
			copy_mob_hdr_ptr->msg_data.bind_update.ack			= src_mob_hdr_ptr->msg_data.bind_update.ack;
			copy_mob_hdr_ptr->msg_data.bind_update.home_reg		= src_mob_hdr_ptr->msg_data.bind_update.home_reg;
			copy_mob_hdr_ptr->msg_data.bind_update.lifetime		= src_mob_hdr_ptr->msg_data.bind_update.lifetime;
			copy_mob_hdr_ptr->msg_data.bind_update.home_address	= inet_address_copy  (src_mob_hdr_ptr->msg_data.bind_update.home_address);
		break;
		
		case Mipv6C_Bind_Ack:
			/*  Copy the binding acknowledgement message.		*/		
			copy_mob_hdr_ptr->msg_data.bind_ack.status			= src_mob_hdr_ptr->msg_data.bind_ack.status;
			copy_mob_hdr_ptr->msg_data.bind_ack.seq				= src_mob_hdr_ptr->msg_data.bind_ack.seq;
			copy_mob_hdr_ptr->msg_data.bind_ack.lifetime 		= src_mob_hdr_ptr->msg_data.bind_ack.lifetime;
		break;
		case Mipv6C_Bind_Error:
			/* Copy the binding error message.					*/
			copy_mob_hdr_ptr->msg_data.bind_error.status			= src_mob_hdr_ptr->msg_data.bind_error.status;
			copy_mob_hdr_ptr->msg_data.bind_error.home_address	= inet_address_copy (src_mob_hdr_ptr->msg_data.bind_error.home_address);
		break;
		default:
			/* For all other mobility message types there is no	*/
			/* message specific information to copy.			*/
		break;
		}	
	
	/* Return the copy of the mobility header.					*/	
	FRET (copy_mob_hdr_ptr);
	}

void
ipv6_mobility_header_destroy (Ipv6T_Mobility_Hdr_Info** src_mob_hdr_pptr)
	{
	/** This function deallocates the memory used by a mobility	**/
 	/** extension header.										**/
	FIN (ipv6_mobility_header_destroy (Ipv6T_Mobility_Hdr_Info** src_mob_hdr_pptr));

	/* Destroy the mobility message fields according to the 	*/
	/* message type.											*/
	switch ((*src_mob_hdr_pptr)->mh_type)
		{
		case Mipv6C_Bind_Update:
			/* Destroy the IP address contained in this header.	*/
			inet_address_destroy ((*src_mob_hdr_pptr)->msg_data.bind_update.home_address);
		break;
		
		case Mipv6C_Bind_Ack:
			/*  No memory to deallocate.						*/		
		break;
		case Mipv6C_Bind_Error:
			/* Destroy the IP address contained in this header.	*/
			inet_address_destroy ((*src_mob_hdr_pptr)->msg_data.bind_error.home_address);
		break;
		default:
			/* For all other mobility message types there is no	*/
			/* memory to deallocate.							*/
		break;
		}	

	/* Deallocate the rest of the message.						*/
	op_prg_mem_free (*src_mob_hdr_pptr); 
	
	FOUT;
	}

void						
ipv6_routing_header_process (IpT_Dgram_Fields** pkt_fields_pptr)
	{
	Ipv6T_Routing_Hdr_Info*	routing_hdr_ptr;
	
	char					addr_str [INETC_ADDR_STR_LEN];		
	char					addr2_str [INETC_ADDR_STR_LEN];			
	char					str1 [256];

	/** This function process the routing header accordingly.		**/
	/** Just Mobile IPv6 support is currently intended, then 		**/
	/** a routing header type 2 is the only one expected. 			**/
	/** Notice that just one address is expected in the header as 	**/
	/** specified for a routing header type 2.						**/
	FIN (ipv6_routing_header_process (IpT_Dgram_Fields** pkt_fields_pptr));
	
	/* Access the routing header in the list of	extension headers.	*/
	routing_hdr_ptr = (Ipv6T_Routing_Hdr_Info *) op_prg_list_remove (ipv6_extension_header_list_get (*pkt_fields_pptr), OPC_LISTPOS_HEAD);

	/* Print debug trace messages.									*/
	if (op_prg_odb_ltrace_active ("mipv6_ext"))
		{
		/* Converting the IPv6 address into a string.				*/
		inet_address_print (addr_str, (*pkt_fields_pptr)->dest_addr);
		
		/* Converting the IPv6 address into a string.				*/
		inet_address_print (addr2_str, routing_hdr_ptr->home_address);
		

		sprintf (str1, "Original destination (CoA) [%s], new destination [%s]", addr_str, addr2_str);
		op_prg_odb_print_major ("MIPv6: Removing Routing Extension Header.", str1, OPC_NIL);
		}
	
	/* Destroy the original destination address set in the IPv6		*/
	/* packet. For MIPv6 these removes the Care-of address.			*/
	inet_address_destroy((*pkt_fields_pptr)->dest_addr);
	
	/* Now assign the address contained in the routing header to 	*/
	/* the IPv6 packet.	For MIPv6 this substitutes the Care-of 		*/
	/* address by the Home address of the mobile node.				*/
	(*pkt_fields_pptr)->dest_addr = inet_address_copy (routing_hdr_ptr->home_address);
		
	/* Set the IPv6 header field Next Header (protocol in the model)*/
	/* to the next header value indicated by the extension header.	*/
	/* Currently a single extension header is supported per IPv6 	*/
	/* packet then it is expected that the next_hdr contains the 	*/
	/* protocol encapsulated within the IPv6 packet (e.g. TCP, IP, 	*/
	/* etc...).														*/
	(*pkt_fields_pptr)->protocol = routing_hdr_ptr->next_hdr;

	/* Deallocate the memory used by the routing header.			*/
	ipv6_routing_header_destroy (&routing_hdr_ptr);
	
	FOUT;
	}

void 
ipv6_routing_hdr_insert (Packet** pkpptr, IpT_Dgram_Fields** ip_dgram_fd_pptr, InetT_Address dest_address)
	{
	Ipv6T_Routing_Hdr_Info*	routing_hdr_ptr;
	
	char					addr_str [INETC_ADDR_STR_LEN];		
	char					addr2_str [INETC_ADDR_STR_LEN];			
	char					str1 [256];
	
	/** This function inserts a routing extension header	**/
	/** in the IP datagram fields.							**/ 
	FIN(ipv6_routing_hdr_insert(Packet** pkpptr , IpT_Dgram_FIelds** ip_dgram_fd_ppt, InetT_Address));
	
	/* Print debug trace messages.							*/
	if (op_prg_odb_ltrace_active ("mipv6_ext"))
		{
		/* Converting the IPv6 address into a string.		*/
		inet_address_print (addr_str, (*ip_dgram_fd_pptr)->src_addr);
		
		/* Converting the IPv6 address into a string.		*/
		inet_address_print (addr2_str, (*ip_dgram_fd_pptr)->dest_addr);
		
		sprintf (str1, "Original packet: src [%s], dest [%s]", addr_str, addr2_str);
		op_prg_odb_print_major ("MIPv6: Adding Routing Header.", str1, OPC_NIL);
		}

	/* Check if there is already any extension 				*/
	/* headers.												*/
	if (!ipv6_extension_header_exists ((*ip_dgram_fd_pptr)))
		{
		/* Create the container for the extension headers.	*/
		(*ip_dgram_fd_pptr)->ipv6_extension_hdr_info_ptr = (IpT_Ipv6_Extension_Headers_Data *) ip_dgram_extension_header_struct_create ();
		}
	
	/* Create the routing extension header indicating the	*/
	/* next protocol carried and the Home Addrees of this 	*/
	/* Mobile Node.											*/
	routing_hdr_ptr = (Ipv6T_Routing_Hdr_Info *) ipv6_routing_header_create ((IpT_Protocol_Type) (*ip_dgram_fd_pptr)->protocol, (*ip_dgram_fd_pptr)->dest_addr);
 
	/* Set the protocol (next_hdr) field in the IP fields 	*/
	/* to indicate the prescence or the routing header as 	*/
	/* the next header.										*/
	(*ip_dgram_fd_pptr)->protocol = IpC_Procotol_Routing_Ext_Hdr;
	
	/* Destroy the original destination address.			*/
	inet_address_destroy ((*ip_dgram_fd_pptr)->dest_addr);
	
	/* Set the destination address as indicated by the 		*/
	/* caller. The new destination address is the Care-of	*/
	/* address of the destination Mobile Node.				*/
	(*ip_dgram_fd_pptr)->dest_addr = inet_address_copy (dest_address);

	/* Also set the internal destination address.			*/
	(*ip_dgram_fd_pptr)->dest_internal_addr = inet_rtab_addr_convert (dest_address);
	
	/* Insert the extension header at the head of the list.	*/
	op_prg_list_insert (ipv6_extension_header_list_get (*ip_dgram_fd_pptr), routing_hdr_ptr , OPC_LISTPOS_HEAD); 
	
	/* Print debug trace messages.							*/
	if (op_prg_odb_ltrace_active ("mipv6_ext"))
		{
		/* Converting the IPv6 address into a string.		*/
		inet_address_print (addr_str, (*ip_dgram_fd_pptr)->src_addr);
		
		/* Converting the IPv6 address into a string.		*/
		inet_address_print (addr2_str, (*ip_dgram_fd_pptr)->dest_addr);
		
		sprintf (str1, "After insertion: src [%s], dest [%s]", addr_str, addr2_str);
		op_prg_odb_print_minor (str1, OPC_NIL);
		}
	
	/* Modify the size of the field "fields" to model the 	*/
	/* contribution of the extension header to the IP 		*/
	/* packet.												*/
	ip_dgram_sup_ipv6_extension_hdr_size_add (pkpptr, ip_dgram_fd_pptr, (int) IpC_Procotol_Routing_Ext_Hdr, 0);
		
	FOUT;
	}

void
ipv6_routing_header_destroy (Ipv6T_Routing_Hdr_Info** route_hdr_info_pptr)
	{
	/** Deallocates the memory used by the routing header		**/
	/** indicated by the caller.								**/
	FIN (ipv6_routing_header_destroy (Ipv6T_Routing_Hdr_Info** route_hdr_info_pptr));
	
	/* Destroy the Home Address.								*/
	inet_address_destroy ((*route_hdr_info_pptr)->home_address);

	/* Deallocate the routing header structure.					*/
	op_prg_mem_free (*route_hdr_info_pptr);
	*route_hdr_info_pptr = OPC_NIL;
	
	FOUT;
	}

Ipv6T_Routing_Hdr_Info*
ipv6_routing_header_create (IpT_Protocol_Type next_hdr, InetT_Address address)
	{
	Ipv6T_Routing_Hdr_Info* routing_hdr_ptr;
	
	/** This function allocates memory for the data structure	**/
	/** that represents an IPv6  Routing Extension Header.		**/
	/** Routing header fields are to be set accordingly with	**/
	/** the parameters passed by the calller.					**/
	/** The Routing Extension Header created here is set as 	**/
	/** Type 2 (for MIPv6 use only).							**/
	FIN (mipv6_routing_header_create (IpT_Protocol_Type next_hdr, InetT_Address address));
	
	/* Allocate memomory fot the destination extension header.	*/
	routing_hdr_ptr = (Ipv6T_Routing_Hdr_Info *) op_prg_pmo_alloc (ipv6_routing_hdr_struct_pmh);
	
	/* Set the next_header field as specified by the caller.	*/	
	routing_hdr_ptr->next_hdr = next_hdr;
	
	/* Set the Home Address option (specified for MIPv6).		*/
	routing_hdr_ptr->home_address = inet_address_copy (address);
	routing_hdr_ptr->routing_type	= 2;
	
	/* Return the destination header.							*/
	FRET (routing_hdr_ptr);
	}

Ipv6T_Routing_Hdr_Info*
ipv6_routing_header_copy (Ipv6T_Routing_Hdr_Info* src_routing_hdr_ptr)
	{
	Ipv6T_Routing_Hdr_Info* copy_routing_hdr_ptr;
	
	/** This function copies the memory for the data structure	**/
	/** that represents an IPv6  Routing Extension Header. It	**/
	/** returns a pointer to the copy.							**/
	FIN (ipv6_routing_header_copy (Ipv6T_Routing_Hdr_Info* src_routing_hdr_ptr));
	
	/* Allocate memomory fot the destination extension header.	*/
	copy_routing_hdr_ptr = (Ipv6T_Routing_Hdr_Info *) op_prg_pmo_alloc (ipv6_routing_hdr_struct_pmh);
	
	/* Set the next_header field as specified by the caller.	*/	
	copy_routing_hdr_ptr->next_hdr = src_routing_hdr_ptr->next_hdr ;
	
	/* Set the Home Address option (specified for MIPv6).		*/
	copy_routing_hdr_ptr->home_address 	= inet_address_copy (src_routing_hdr_ptr->home_address);
	copy_routing_hdr_ptr->routing_type	= src_routing_hdr_ptr->routing_type;
	
	/* Return the destination header.							*/
	FRET (copy_routing_hdr_ptr);
	}

void
ipv6_destination_header_process (IpT_Dgram_Fields** pkt_fields_pptr)
	{
	Ipv6T_Destination_Hdr_Info*	destination_hdr_ptr;
	char						addr_str [INETC_ADDR_STR_LEN];		
	char						addr2_str [INETC_ADDR_STR_LEN];		
	char						str1 [256];	
	
	/** This function process the destination header accordingly.	**/
	/** Just support for Mobile IPv6 is currently intended, then 	**/
	/** the destination header is processed as specified at the 	**/
	/** MIPv6 draft.									 			**/
	/** The caller must check that the next header in the extension	**/
	/** headers list is a destination header.						**/
	FIN (ipv6_destination_header_process (IpT_Dgram_Fields** pkt_fields_pptr));
		
	/* Access the routing header in the list of		*/
	/* extension headers.							*/
	destination_hdr_ptr = (Ipv6T_Destination_Hdr_Info *) op_prg_list_remove (ipv6_extension_header_list_get (*pkt_fields_pptr), OPC_LISTPOS_HEAD);

	/* Print debug trace messages.									*/
	if (op_prg_odb_ltrace_active ("mipv6_ext"))
		{
		/* Converting the IPv6 address into a string.				*/
		inet_address_print (addr_str, (*pkt_fields_pptr)->src_addr);
		
		/* Converting the IPv6 address into a string.				*/
		inet_address_print (addr2_str, destination_hdr_ptr->home_address);
		

		sprintf (str1, "Original source (CoA) (%s), new source (%s)", addr_str, addr2_str);
		op_prg_odb_print_major ("MIPv6: Removing Destination Extension Header.", str1, OPC_NIL);
		}
	
	/* Destroy the original source address set in the IPv6 packet.	*/
	/* For MIPv6 these removes the Care-of address sent originally 	*/
	/* by the mobile node.											*/
	inet_address_destroy ((*pkt_fields_pptr)->src_addr);
	
	/* Now assign the address contained in the destination header 	*/
	/* to the source field of the IPv6 packet.	For MIPv6 this 		*/
	/* substitutes the Care-of address by the Home address of the 	*/
	/* mobile node.													*/
	(*pkt_fields_pptr)->src_addr = inet_address_copy (destination_hdr_ptr->home_address);
	
	/* Get the next header value from the destination header.		*/
	(*pkt_fields_pptr)->protocol = destination_hdr_ptr->next_hdr;

	/* Deallocate the destination header memory.					*/	
	ipv6_destination_header_destroy (&destination_hdr_ptr);
	
	/* Send the packet back to IP.									*/
	FOUT;
	}
	
void
ipv6_destination_header_destroy (Ipv6T_Destination_Hdr_Info** dest_hdr_info_pptr)
	{
	/** Deallocates the memory used by the data structure that 	**/
	/** represents a destination extension header.				**/
	FIN (ipv6_destination_header_destroy (Ipv6T_Destination_Hdr_Info** dest_hdr_info_pptr));
	
	/* Destroy the Home Address.								*/
	inet_address_destroy ((*dest_hdr_info_pptr)->home_address);

	/* Deallocate the routing header structure.					*/
	op_prg_mem_free (*dest_hdr_info_pptr);
	*dest_hdr_info_pptr = OPC_NIL;
	
	FOUT;
	}

Ipv6T_Destination_Hdr_Info*
ipv6_destination_header_create (IpT_Protocol_Type next_hdr, InetT_Address address)
	{
	Ipv6T_Destination_Hdr_Info* destination_hdr_ptr;
	
	/** This function allocates memory for the data structure	**/
	/** that represents an IPv6  Destination Extension Header.	**/
	/** Destination header fields will be set accordingly with	**/
	/** the parameters passed by the calller.					**/
	/** The Destination Extension Header created here uses the	**/
	/** Home Address Option specified for MIPv6.				**/
	FIN (mipv6_destination_header_create (int next_hdr, InetT_Address address));
	
	/* Allocate memomory fot the destination extension header.	*/
	destination_hdr_ptr = (Ipv6T_Destination_Hdr_Info *) op_prg_pmo_alloc (ipv6_destination_hdr_struct_pmh);
	
	/* Set the next_header field as specified by the caller.	*/	
	destination_hdr_ptr->next_hdr = next_hdr;
	
	/* Set the Home Address option (specified for MIPv6).		*/
	destination_hdr_ptr->home_address = inet_address_copy (address);
	
	/* Return the destination header.							*/
	FRET (destination_hdr_ptr);
	}

Ipv6T_Destination_Hdr_Info*
ipv6_destination_header_copy (Ipv6T_Destination_Hdr_Info* src_destination_hdr_ptr)
	{
	Ipv6T_Destination_Hdr_Info* copy_destination_hdr_ptr;
	
	/** This function copies the memory for the data structure	**/
	/** that represents an IPv6  Destination Extension Header.	**/
	FIN (ipv6_destination_header_copy (Ipv6T_Destination_Hdr_Info* src_destination_hdr_ptr));
	
	/* Allocate memomory fot the destination extension header.	*/
	copy_destination_hdr_ptr = (Ipv6T_Destination_Hdr_Info *) op_prg_pmo_alloc (ipv6_destination_hdr_struct_pmh);
	
	/* Set the next_header field as specified by the caller.	*/	
	copy_destination_hdr_ptr->next_hdr = src_destination_hdr_ptr->next_hdr;
	
	/* Set the Home Address option (specified for MIPv6).		*/
	copy_destination_hdr_ptr->home_address = *inet_address_copy_dynamic (&src_destination_hdr_ptr->home_address);
	
	/* Return the destination header.							*/
	FRET (copy_destination_hdr_ptr);
	}

void
ipv6_destination_hdr_insert (Packet** pkpptr, IpT_Dgram_Fields** ip_dgram_fd_pptr, InetT_Address src_address)
	{
	Ipv6T_Destination_Hdr_Info* destination_hdr_ptr;
	
	char						addr_str [INETC_ADDR_STR_LEN];		
	char						addr2_str [INETC_ADDR_STR_LEN];		
	char						str1 [256];
	
	/** This function inserts a destination extension 		**/
	/** header in the IP datagram fields.					**/ 
	FIN(ipv6_destination_hdr_insert (Packet** pkpptr, IpT_Dgram_Fields** ip_dgram_fd_pptr, InetT_Address src_address));

	/* Print debug trace messages.							*/
	if (op_prg_odb_ltrace_active ("mipv6_ext"))
		{
		/* Converting the IPv6 address into a string.		*/
		inet_address_print (addr_str, (*ip_dgram_fd_pptr)->src_addr);
		
		/* Converting the IPv6 address into a string.		*/
		inet_address_print (addr2_str, (*ip_dgram_fd_pptr)->dest_addr);
		sprintf (str1, "Original packet: src [%s], dest [%s]", addr_str, addr2_str);
		op_prg_odb_print_major ("MIPv6: Adding Destination Header.", str1, OPC_NIL);
		}
	
	/* Check if there is already any extension 				*/
	/* headers.												*/
	if (!ipv6_extension_header_exists ((*ip_dgram_fd_pptr)))
		{
		/* Create the container for the extension headers.	*/
		(*ip_dgram_fd_pptr)->ipv6_extension_hdr_info_ptr = (IpT_Ipv6_Extension_Headers_Data *) ip_dgram_extension_header_struct_create ();
		}
	
	/* Create the routing extension header indicating the	*/
	/* next protocol carried and the Home Addrees of this 	*/
	/* Mobile Node.											*/
	destination_hdr_ptr = (Ipv6T_Destination_Hdr_Info *) ipv6_destination_header_create ((IpT_Protocol_Type) (*ip_dgram_fd_pptr)->protocol, (*ip_dgram_fd_pptr)->src_addr);
 
	/* Set the protocol (next_hdr) field in the IP fields 	*/
	/* to indicate the prescence or the routing header as 	*/
	/* the next header.										*/
	(*ip_dgram_fd_pptr)->protocol = IpC_Procotol_Destination_Ext_Hdr;
	
	/* Destroy the original destination address.			*/
	inet_address_destroy ((*ip_dgram_fd_pptr)->src_addr);
	
	/* Set the destination address as indicated by the 		*/
	/* caller. The new destination address is the Care-of	*/
	/* address of the destination Mobile Node.				*/
	(*ip_dgram_fd_pptr)->src_addr = inet_address_copy (src_address);

	/* Also set the internal source address.				*/
	(*ip_dgram_fd_pptr)->src_internal_addr = inet_rtab_addr_convert (src_address);

	/* Insert the extension header at the head of the list.	*/
	op_prg_list_insert (ipv6_extension_header_list_get (*ip_dgram_fd_pptr), destination_hdr_ptr , OPC_LISTPOS_HEAD); 
	
	/* Print debug trace messages.							*/
	if (op_prg_odb_ltrace_active ("mipv6_ext"))
		{
		/* Converting the IPv6 address into a string.		*/
		inet_address_print (addr_str, (*ip_dgram_fd_pptr)->src_addr);
		
		/* Converting the IPv6 address into a string.		*/
		inet_address_print (addr2_str, (*ip_dgram_fd_pptr)->dest_addr);
		sprintf (str1, "After Insertion: src [%s]  dest [%s]", addr_str, addr2_str);
		op_prg_odb_print_minor (str1, OPC_NIL);
		}
	
	/* Modify the size of the field "fields" to model the 	*/
	/* contribution of the extension header to the IP 		*/
	/* packet.												*/
	ip_dgram_sup_ipv6_extension_hdr_size_add (pkpptr, ip_dgram_fd_pptr, (int) IpC_Procotol_Routing_Ext_Hdr, 0);
		
	FOUT;
	}

void
ipv6_mobility_hdr_insert (IpT_Dgram_Fields* ip_dgram_fd_ptr, Ipv6T_Mobility_Hdr_Info* mob_hdr_ptr)
	{
	char						str1 [256];
	
	/** This function inserts the mobility extension 		**/
	/** header passed by the caller, into the IP datagram	**/
	/** fields.												**/ 
	FIN(ipv6_mobility_hdr_insert (IpT_Dgram_Fields* ip_dgram_fd_ptr, Ipv6T_Mobility_Hdr_Info* mob_hdr_ptr));

	/* Print debug trace messages.							*/
	if (op_prg_odb_ltrace_active ("mipv6_mob_ext"))
		{
		sprintf (str1, "MIPv6: Adding Mobility Header Header Type (%d)", mob_hdr_ptr->mh_type);
		op_prg_odb_print_major (str1, OPC_NIL);
		}
	
	/* Check if there is already any extension 				*/
	/* headers.												*/
	if (!ipv6_extension_header_exists (ip_dgram_fd_ptr))
		{
		/* Create the container for the extension headers.	*/
		ip_dgram_fd_ptr->ipv6_extension_hdr_info_ptr = (IpT_Ipv6_Extension_Headers_Data *) ip_dgram_extension_header_struct_create ();		
		}
	
	/* Insert the mobility header in the list of extension	*/
	/* headers.												*/
	op_prg_list_insert (ipv6_extension_header_list_get (ip_dgram_fd_ptr), mob_hdr_ptr , OPC_LISTPOS_TAIL); 
		
	FOUT;
	}

