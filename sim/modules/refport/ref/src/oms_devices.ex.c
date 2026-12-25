/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_devices.ex.c (16395 bytes, 416 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_devices.c: 					*/
/* Opnet Model Support package		*/
/* Devices sub-package				*/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Symbol for export */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */
#include "opnet.h"
#include <string.h>
#include "oms_devices.h"
#include "ip_notif_log_support.h"
#include "oms_bgutil.h"
#include <rip_ng.h> /* for RIPNGC_PORT_NUMBER */
#include <ip_rte_v4.h>

/* ---- (SECTION_LSC) Local Symbolic Constants ---- */

/* ---- (SECTION_LP) Local Prototypes ---- */

static void                     oms_dv_proxy_info_table_build (Objid node_objid, List** proxy_info_table_lpptr);
static OmsT_Dv_Proxy_Info*      oms_dv_proxy_elem_create (Objid proxy_desc_objid);
static void                     oms_dv_port_info_get (Packet* pkptr, OmsT_Dv_Port* local_port_ptr, OmsT_Dv_Port* remote_port_ptr, Boolean* fragment);

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */


OMSC_EXPORT Boolean
oms_dv_device_is_firewall (Objid node_objid, List** proxy_info_table_lpptr)
	{
	Boolean   firewall = OPC_FALSE;

	/** This fucntion determines whether the node has been      **/
	/** configured as a firewall node.                          **/
	FIN (oms_dv_firewall_notice (Objid node_objid, List** proxy_info_table_lpptr));

	/* Check the existence of the attribute "Proxy Server        */
	/* Information". The nodes that are configured as firewalls  */
	/* has this attribute as a node model attribute.             */
	firewall = op_ima_obj_attr_exists (node_objid, "Proxy Server Information");

	/* If firewall configuration is true, then build the proxy   */
	/* server information table.                                 */
	if (firewall == OPC_TRUE)
	  {
	  oms_dv_proxy_info_table_build (node_objid, proxy_info_table_lpptr);
	  }

	FRET (firewall);
	}


OMSC_EXPORT Boolean
oms_dv_device_is_cache_server (Objid node_objid)
	{
	Boolean     cache_server = OPC_FALSE;
	double		hit_rate_thresh;
	
	/** This function determines whether the node has been      **/
	/** configured as a cache server node.                      **/
	FIN (oms_dv_device_is_cache_server (node_objid));

	/* Check the node attribute "Cache Hit Rate" to determine	*/
	/* if the node is a cache server.							*/
	if (op_ima_obj_attr_exists (node_objid, "Cache Hit Rate") == OPC_TRUE)
		{
		/* Read in the cache hit rate and make sure it's valid */
		op_ima_obj_attr_get (node_objid, "Cache Hit Rate", &hit_rate_thresh);

		if (hit_rate_thresh >= 0.0)
			{
			cache_server = OPC_TRUE;
			}
		}
	FRET (cache_server);
	}

OMSC_EXPORT Boolean
oms_dv_device_is_ipcloud (Objid node_objid, Objid PRG_ARG_UNUSED(module_objid))
    {
    /* Initialize the ipcloud state variable to false               */
	Boolean	ipcloud_flag = OPC_FALSE;

    /* This function determines whether the packet latency compound */
    /* attribute is present on the node. If yes then the node is    */
    /* an ipcloud node.												*/ 
    FIN (ip_device_is_ipcloud (node_objid));

    /* Packet Latency compound attribute will only exist if the     */
    /* current node is a ipcloud node.                              */
    ipcloud_flag = op_ima_obj_attr_exists (node_objid, "Packet Latency (secs)") || 
                   op_ima_obj_attr_exists (node_objid, "Packet Latency");

	/*	Return the value of the ipcloud_flag 						*/ 
    FRET (ipcloud_flag);
    }



OMSC_EXPORT Boolean
oms_dv_firewall_accept (Packet* pkptr, List* proxy_info_table_lptr, double* delay_ptr)
	{
	OmsT_Dv_Port		  	remote_port = OmsC_Dv_Rem_Port_Unspec;
	OmsT_Dv_Port		  	local_port = OmsC_Dv_Loc_Port_Unspec;
	OmsT_Dv_Port		  	application = OmsC_Dv_Loc_Port_Unspec;
	int                     list_size, i;
	OmsT_Dv_Proxy_Info*     proxy_info_ptr = OPC_NIL;
	Boolean                 fragment = OPC_FALSE;
	IpT_Dgram_Fields*	  	ip_dgram_fd_ptr;
	int         			protocol;

	/** This function determines whether the arriving packet    **/
	/** will be accepted by the proxy servers on the firewall.  **/
	/** If a proxy server for the application which the packet  **/
	/** belongs to exists, then the packet is accepted and the  **/
	/** associated proxy server delay is computed.              **/
	FIN (oms_dv_firewall_accept (Packet* pkptr, double* delay_ptr));

	/* Initialize the proxy server delay.                        */
	*delay_ptr = 0;

	/* Accept all the datagrams containing routing information   */
	/* without any delay as well as the background traffic       */
	/* packets. Check the protocol field to determine whether    */
	/* the packet contains routing data or whether it is a       */
	/* background traffic packet.                                */
	op_pk_nfd_access (pkptr, "fields", &ip_dgram_fd_ptr);
	protocol = (IpT_Protocol_Type) ip_dgram_fd_ptr->protocol;
	if ((protocol == IpC_Protocol_Ospf)  || 
		(protocol == IpC_Protocol_Igrp)  || 
		(protocol == IpC_Protocol_Icmp)  ||
        (protocol == IpC_Protocol_Eigrp) || 
	    (protocol == IpC_Protocol_Igmp)  || 
	    (protocol == IpC_Protocol_Basetraf))
	    {
	    FRET (OPC_TRUE);
	    }
	
	/* Port numbers in TCP or UDP headers uniquely specify the   */
	/* application which the datagram belongs to. Obtain this    */
	/* port information. Also check whether the datagram is a    */
	/* fragment and not containing a TCP or UDP header.          */
	oms_dv_port_info_get (pkptr, &remote_port, &local_port, &fragment);

	/* Accept every IP fragment that does not contain the        */
	/* header of the encapsulated data.                          */
	if (fragment == OPC_TRUE)
	    {
	    FRET (OPC_TRUE);
	    }

	/* Accept the datagram without any delay if the encapsulated */
	/* TCP or UDP packets contain BGP, RIP or RIPng routing packets*/
	if ((remote_port == RIPC_PORT_NUMBER)		|| (local_port == RIPC_PORT_NUMBER) ||
		(remote_port == RIPNGC_PORT_NUMBER)		|| (local_port == RIPNGC_PORT_NUMBER) ||
	    (remote_port == TCPC_BGP_RESERVED_PORT) || (local_port  == TCPC_BGP_RESERVED_PORT))
	    {
	    FRET (OPC_TRUE);
	    }

	/* If either of the ports (or both) is unspecified then      */
	/* either the packet is not an IP datagram or the packet     */
	/* does not contain data of a known application. Set         */
	/* application to 'other' so that we will apply firewall's   */
	/* policy for packets of unrecognized applications.          */
	if ((remote_port == OmsC_Dv_Rem_Port_Unspec) || (local_port == OmsC_Dv_Loc_Port_Unspec))
	    {
	    application = OmsC_Dv_Other_Applications;
	    }

	/* One of the port info specifies the application, where the */
	/* other one has a high value (>1000). Pick the one that is  */
	/* within the range.                                         */
	else if ((remote_port >= OmsC_Dv_Ftp_Port) && (remote_port <= OmsC_Dv_Voice_Port))
  	    {
	    application = remote_port;
	    }
	else if ((local_port >= OmsC_Dv_Ftp_Port) && (local_port <= OmsC_Dv_Voice_Port))
	    {
	    application = local_port;
	    }

	if ((remote_port == OmsC_Dv_Cust_App_Port) || (local_port == OmsC_Dv_Cust_App_Port)) 
		 {
		 /* This is a custom application */ 
		 application = OmsC_Dv_Cust_App_Port;
		 }

	/* Determine the size of the Proxy Information Table		*/
	list_size = op_prg_list_size (proxy_info_table_lptr);

	/* If application is found, serach for the proxy server.     */
	if (application > OmsC_Dv_Loc_Port_Unspec)
  	    {
        /* Loop over the proxy server table.                     */  
	    for (i = 0; i < list_size; i++)
	        {
			proxy_info_ptr = (OmsT_Dv_Proxy_Info *) op_prg_list_access (proxy_info_table_lptr, i);

			/* Compare the proxy server's application with       */
			/* packet's application.                             */
			if (proxy_info_ptr->application == application)
			    {
	
			    /* Proxy server found. Determine the latency.    */
			    /* Make sure it is non-negative.                 */
			    do
			        {
			        *delay_ptr = oms_dist_outcome (proxy_info_ptr->latency_dhandle);
			        } while (*delay_ptr < 0.0);
	
			    /* Accept the packet/deny packet based on        */
			    /* existence of the proxy server.                */
			    FRET (proxy_info_ptr->accept);
			    }
	        }
	    }

	/* There is not an entry in the table for the application to */
	/* which the packet belongs to. Accept/reject the datagram   */
	/* based on the firewall's policy for 'other' applications.  */

	/* Loop over the proxy server table. Start from bottom since */
	/* it is more likely that entry for 'other' application will */
	/* be at the bottom of the list.                             */
	for (i = list_size - 1; i >= 0; i--)
	    {
	    proxy_info_ptr = (OmsT_Dv_Proxy_Info *) op_prg_list_access (proxy_info_table_lptr, i);
	    if (proxy_info_ptr->application == OmsC_Dv_Other_Applications)
			{

			/* Entry for 'other' applications is found.          */
			/* Determine the latency. Make sure it is            */
			/* non-negative.                                     */
			do
			   {
			   *delay_ptr = oms_dist_outcome (proxy_info_ptr->latency_dhandle);
			   } while (*delay_ptr < 0.0);

	        /* Accept the packet/deny packet based on            */
	        /* firewall policy for unknown applications.         */
	        FRET (proxy_info_ptr->accept);
	        }
	    }

	/* Application of the packet is unknown and there is no      */
	/* entry in the table for unrecognized applications. Reject  */
	/* the packet.                                               */
	FRET (OPC_FALSE);
	}


OMSC_EXPORT OmsT_Dv_Port
oms_dv_port_from_application_name (const char* application_name)
    {

    /** This function returns the corresponding port number for the    **/
    /** application specified by the input string.                     **/ 
    FIN (oms_dv_port_from_application_name (char* application_name));

    /* If it is a known application return the corresponding port       */
    /* number.                                                          */
    if (strcmp (application_name, "Custom Application")      == 0) { FRET (OmsC_Dv_Cust_App_Port); }
    else if (strcmp (application_name, "Database")         	 == 0) { FRET (OmsC_Dv_Database_Port); }
    else if (strcmp (application_name, "Email")              == 0) { FRET (OmsC_Dv_Email_Port); }
    else if (strcmp (application_name, "Ftp")                == 0) { FRET (OmsC_Dv_Ftp_Port); }
    else if (strcmp (application_name, "Http")               == 0) { FRET (OmsC_Dv_Http_Port); }
    else if (strcmp (application_name, "Print")              == 0) { FRET (OmsC_Dv_Print_Port); }
    else if (strcmp (application_name, "Remote Login")       == 0) { FRET (OmsC_Dv_Rlogin_Port); }
    else if (strcmp (application_name, "Video Conferencing") == 0) { FRET (OmsC_Dv_Video_Port); }
    else if (strcmp (application_name, "Voice")              == 0) { FRET (OmsC_Dv_Voice_Port); }
    else if (strcmp (application_name, "Other Applications") == 0) { FRET (OmsC_Dv_Other_Applications); }
 
    /* Unknown application, return 'unspecified' as port number.        */
    FRET (OmsC_Dv_Loc_Port_Unspec);
    }


/* ---- (SECTION_ICP) Internally Callable Procedures ---- */

static void
oms_dv_proxy_info_table_build (Objid node_objid, List** proxy_info_table_lpptr)
    {
    Objid                 proxy_info_objid, i_th_proxy_desc_objid;
    int                   num_proxies;
    int                   i;
    OmsT_Dv_Proxy_Info*   proxy_info_ptr;

    /** This function builds the proxy server table of the firewall    **/
    /** node based on the information specified with the Proxy Server  **/
    /** Info compound attribute.                                       **/
    FIN (oms_dv_proxy_info_table_build (Objid node_objid, List** proxy_info_table_lpptr));

    /* Create the table as a list.                                      */
    *proxy_info_table_lpptr = op_prg_list_create ();

    /* Get the object ID of the Proxy Server Info attribute.            */
    op_ima_obj_attr_get (node_objid, "Proxy Server Information", &proxy_info_objid);

    /* Obtain the total number of proxies.				*/
    num_proxies = op_topo_child_count (proxy_info_objid, OPC_OBJTYPE_GENERIC);
	
    /* Loop through each entry and create an element in the		*/
    /* proxy server information table.									*/
    for (i = 0; i < num_proxies; i++)
		{
		/* Obtain the i_th proxy specification.		     		*/
		i_th_proxy_desc_objid = op_topo_child (proxy_info_objid, OPC_OBJTYPE_GENERIC, i);
	
		/* Create an element to be stored in the proxy server table	*/
   	    /* based on attributes set on the compound attribute.	*/
		proxy_info_ptr = oms_dv_proxy_elem_create (i_th_proxy_desc_objid);
	
		/* Insert this element in the proxy table.				*/
		op_prg_list_insert (*proxy_info_table_lpptr, proxy_info_ptr, OPC_LISTPOS_TAIL);
		}

    FOUT;
    }

static OmsT_Dv_Proxy_Info *
oms_dv_proxy_elem_create (Objid proxy_desc_objid)
	{
	OmsT_Dv_Proxy_Info*	proxy_info_ptr;
	char 				application_name [64];
	static Boolean		proxy_info_poolmem_defined = OPC_FALSE;
	static Pmohandle	proxy_info_pmh;
	char               	latency_dist_string [128];

	/** This function creates a proxy information structure and  **/
	/** fills it.												**/
	FIN (oms_dv_proxy_elem_create (Objid slot_desc_objid));


	/* "Pooled" memory is used to allocate memory locations 	*/
	/* that contain proxy information. If the pooled memory		*/
	/* object has not yet been defined, do so now, prior to		*/
	/* allocation.												*/
	if (proxy_info_poolmem_defined == OPC_FALSE)
		{
		proxy_info_pmh = op_prg_pmo_define ("Proxy Info allocation block", sizeof (OmsT_Dv_Proxy_Info), 11);

		/* Prevent redundant definition.						*/
		proxy_info_poolmem_defined = OPC_TRUE;
		}

	/* Allocate memory for the data structure to contain proxy	*/
	/* information.						 						*/
	proxy_info_ptr = (OmsT_Dv_Proxy_Info *) op_prg_pmo_alloc (proxy_info_pmh);

	/* Get the application name string and obtain the corresponding */
	/* port number.                                                 */
	op_ima_obj_attr_get (proxy_desc_objid, "Application", application_name);
	proxy_info_ptr->application = oms_dv_port_from_application_name (application_name);

	/* Get info about existence of a proxy server for the           */
	/* application.                                                 */
	op_ima_obj_attr_get (proxy_desc_objid, "Proxy Server Deployed", &(proxy_info_ptr->accept));

	/* Get the proxy server latency information. It consists of     */
	/* latency PDF and its argument string.                         */
	op_ima_obj_attr_get (proxy_desc_objid, "Latency (secs)", latency_dist_string);

	/* Load the distribution.                                       */
	if (strcmp (latency_dist_string, "None") == 0)
	   proxy_info_ptr->latency_dhandle = oms_dist_load ("constant", 0.0, 0.0);
	else
	   proxy_info_ptr->latency_dhandle = oms_dist_load_from_string (latency_dist_string);

	/* Return the proxy server table entry.                         */
	FRET (proxy_info_ptr);
	}

void
oms_dv_port_info_get (Packet* ip_pkptr, OmsT_Dv_Port* local_port_ptr, OmsT_Dv_Port* remote_port_ptr, Boolean* fragment)
	{
	char				pk_format [256];
	IpT_Pkt_Socket_Info	socket_info;
	
	/** Get local and remote port information from TCP or   **/
	/** UDP segment that is encapsulated in the IP datagram.**/
	FIN (oms_dv_port_info_get (ip_pkptr, local_port_ptr, remote_port_ptr, fragment));

	/* Initialize the return values.                         */
	*fragment = OPC_FALSE;
	*remote_port_ptr = OmsC_Dv_Rem_Port_Unspec;
	*local_port_ptr  = OmsC_Dv_Loc_Port_Unspec;

	/* Check whether this is an IP datagram.			     */
	op_pk_format (ip_pkptr, pk_format);
	if (strcmp (pk_format, "ip_dgram_v4") == 0)
		{
		ip_support_ip_pkt_socket_info_extract (ip_pkptr, &socket_info);
		*fragment = socket_info.non_initial_frag;

		if (socket_info.source_port != -1)
			*local_port_ptr = (OmsT_Dv_Port) socket_info.source_port;

		if (socket_info.dest_port != -1)
			*remote_port_ptr = (OmsT_Dv_Port) socket_info.dest_port;
		
		ip_support_ip_pkt_socket_info_contents_destroy (&socket_info);
		}
		
	FOUT;
    }

