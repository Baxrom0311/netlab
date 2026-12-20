/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/app_bgutil_support.h (3941 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** app_bgutil_support.h                 **/

/**	This file data type definitions and	 **/
/**	macro definitions used by the        **/
/** Application Bgutil Package.		     **/

/****************************************/
/*       Copyright (c)  2001-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef	_APP_BGUTIL_SUPPORT_H_INCLUDED_
#define _APP_BGUTIL_SUPPORT_H_INCLUDED_


/***** Include Files *****/

#include <opnet.h>
#include <oms_pr.h>
#include <ams_interfaces_v2.h>
#include <oms_basetraf_ext.h>
#include <oms_bgutil.h>
#include <tpal_ip_v3.h>
#include <ip_addr_v4.h>
#include <nato.h>

#include <oms_dim_stat_support.h>
 
#if defined (__cplusplus)
extern "C" {
#endif


/*----- Macro Definitions  -----------------*/

#define        APPC_BGUTIL_PROTOCOL_IP       "IP"
#define        APPC_BGUTIL_TRAFFIC_GEN        101
#define        APPC_BGUTIL_TCP_HEADER_SIZE    20
#define        APPC_BGUTIL_UDP_HEADER_SIZE    8

/* Handle definition macro to hide structure from user */
#define        AppT_Bgutil_Node_Handle        AppT_Bgutil_Node_Info*

/*----- Data Structure Definitions  -----------------*/

typedef struct
	{
	Objid                 ip_module_objid;
    InetT_Address           ip_addr;    
    int                   instrm_from_ip_encap;
	} AppT_Bgutil_IP_Data;

typedef struct
	{
    OmsT_Protocol         tim_protocol;
    Objid                 tim_src_module_objid;
    int                   mtu;
    void*                 protocol_specific_data_ptr;
	} AppT_Bgutil_Node_Info;


typedef struct
	{
	OmsT_Protocol      		transport_protocol;
	int                		tos;
    int                		conn_class;
	double			   		hold_time;
	double			   		bandwidth;
	double			   		packets_per_sec;
	OmsT_Bgutil_Pdf    		packet_size_pdf;
	double			   		packet_size_variance;
	double			   		pk_size_std_dev;
	OmsT_Bgutil_Pdf    		packet_IAtime_pdf;
	double			   		packet_IAtime_variance;
    Stathandle*        		ete_delay_stathndl_ptr;
	} AppT_Bgutil_Traffic_Params;

/*-----SECTION-ECP (Externally Callable Procedures) -----------------*/
AppT_Bgutil_Node_Handle  app_bgutil_node_info_create (Objid src_node_objid);

Compcode app_bgutil_traf_gen (AppT_Bgutil_Node_Handle	src_handle,
	                          AppT_Bgutil_Node_Handle   dest_handle,
	                          OmsT_Protocol             transport_protocol,
	                          int				        tos,
					          int				        conn_class,
					          double			   	    hold_time,
					          double			   	    bandwidth,
					          double			   	    packets_per_sec,
					          OmsT_Bgutil_Pdf   	    packet_size_pdf,
					          double			   	    packet_size_variance,
					          double			   	    pk_size_std_dev,
					          OmsT_Bgutil_Pdf   	    packet_IAtime_pdf,
					          double			   	    packet_IAtime_variance,
					          Stathandle*				ete_delay_stathndl_ptr,
							  const char*				demand_name);

double*  app_bgutil_generation_index_get (void);

Packet*  app_bgutil_tracer_pk_create (Objid				    tim_src_module_objid,
	                                  Objid				    tim_dest_module_objid,
							          double			   	hold_time,
							          double			   	bandwidth,
							          double			   	packets_per_sec,
							          OmsT_Bgutil_Pdf   	packet_size_pdf,
							          double			   	packet_size_variance,
							          double			   	pk_size_std_dev,
							          OmsT_Bgutil_Pdf   	packet_IAtime_pdf,
							          double			   	packet_IAtime_variance,
							          Stathandle*			ete_delay_stathndl_ptr,
									  const char*			demand_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* _APP_BGUTIL_SUPPORT_H_INCLUDED_ */

