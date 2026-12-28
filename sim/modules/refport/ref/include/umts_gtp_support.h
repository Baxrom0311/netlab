/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/umts_gtp_support.h (5819 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** umts_gtp_support.h								**/
/** File that defines data structures and constants	**/

/*****************************************************/
/*           Copyright (c) 1987-2008                 */
/*          by OPNET Technology, Inc.                */  
/*            (A Delaware Corporation)               */  
/*        7255 Woodmont Av., Suite 250               */  
/*     Bethesda, MD 20814, U.S.A.     				 */
/*              All Rights Reserved.                 */  
/*****************************************************/

/* Protect against multiple includes.   	*/
#ifndef _GTP_SUPPORT_H_INCLUDED_
#define _GTP_SUPPORT_H_INCLUDED_

/****** Include files ******/
#include <opnet.h>
/*#include "ip_addr_v4.h"
#include "ip_rte_support.h"*/
#include "umts_defs.h"
#include "ip_addr_v4.h"
#include "ip_rte_support.h"

/* Macros.	*/

#if defined (__cplusplus)
extern "C" {
#endif

/** Constants defintition					**/
#define UMTSC_GTP_VERSION	  	0	
#define	UMTSC_GTP_SSN_FLAG		0	
#define UMTSC_GTP_GTP_PACKET	1
#define UMTSC_ZERO_DELAY		0.0
#define UMTSC_GTP_FROM_IP_STRM	10

/* Identifies a process interrupt sent from 	*/
/* higher layers to GTP process.				*/
#define	UMTSC_GTP_CMD_CREATE_PDP_REQ		500
#define	UMTSC_GTP_CMD_DEL_PDP_REQ			501

#define UMTSC_GTP_CMD_TUNNEL_CREATE			502
#define UMTSC_GTP_CMD_TUNNEL_REMOVE			503

#define	UMTSC_GTP_CMD_TUNNEL_ACTIVATE		504
#define	UMTSC_GTP_CMD_TUNNEL_STANDBY		505
#define	UMTSC_GTP_CMD_TUNNEL_NON_STANDBY	506

#define UMTSC_GTP_CMD_RANAP_RAB_START		507

#define	UMTSC_GTP_TUNNEL_STATUS_ACTIVE		1	
#define	UMTSC_GTP_TUNNEL_STATUS_INACTIVE	0

#define UMTSC_GTP_HIGHER_LAYER_MSG			600
#define UMTSC_GTP_NOT_USED					-1

#define UMTSC_GTP_IP_STRM_INDEX				0
#define UMTSC_GTP_SERVING_GGSN_INDEX		0

typedef enum 
	{
	UmtsC_Gtp_Sgsn = 0,
	UmtsC_Gtp_Ggsn,
	UmtsC_Gtp_Rnc,	
	UmtsC_Gtp_None,
	UmtsC_Gtp_Invalid
	} UmtsT_Gtp_Gsn_Node_Type;

/* GTP signaling messages.					*/
typedef enum
	{
	UmtsC_Gtp_Echo_Request 					= 1,
	UmtsC_Gtp_Echo_Response,
	UmtsC_Gtp_Create_Pdp_Context_Request	= 16,
	UmtsC_Gtp_Create_Pdp_Context_Response,
	UmtsC_Gtp_Update_Pdp_Context_Request,		
	UmtsC_Gtp_Update_Pdp_Context_Response,	
	UmtsC_Gtp_Delete_Pdp_Context_Request,		
	UmtsC_Gtp_Delete_Pdp_Context_Response,	
	UmtsC_Gtp_Pdu_Notification_Request		= 27,
	UmtsC_Gtp_Pdu_Notification_Response,
	UmtsC_Gtp_Data							= 255,

	/* These values are used for simualation*/
	/* purposes, not a valid value for GTP	*/
	/* messages. It is used to recognize 	*/
	/* RANAP messages across Iu interrface.	*/
	UmtsC_Gtp_Ranap_Sig						= 256,
	UmtsC_Gtp_Hl_Sig
	} UmtsT_Gtp_Msg_Type;

/* GTP signaling causes.					*/
typedef enum
	{
	UmtsC_Gtp_Not_Used					= 0,
	UmtsC_Gtp_Request_Accepted			= 128,
	UmtsC_Gtp_No_Resources_Available	= 199
	} UmtsT_Gtp_Cause;

/* GTP packet header fields.				*/
typedef struct
	{
	int			version;
	int			protocol_type;
	int			snn;
	int			msg_type;
	int			length;
	int			sequence_num;
	char		teid [UMTSC_TEID_STR_SIZE];	
	char		flow_label [UMTSC_TEID_STR_SIZE];
	} UmtsT_Gtp_Pk_Fields;

/* GTP signaling structure. Use for 		*/
/* simulation purposes.						*/
typedef struct
	{
	IpT_Address 	ue_addr;
	int				ue_qos;
	IpT_Address		gsn_source_addr;
	UmtsT_Gtp_Cause	cause;
	} UmtsT_Gtp_Pk_Sig_Info;

/* Used in the Ici that interfaces higher layer 	*/
/* UMTS protocols and GTP layer (umts_gtp_iface).	*/
typedef struct UmtsT_Gtp_Iface_Info
	{
	char			teid [UMTSC_TEID_STR_SIZE];
	IpT_Address		rem_addr;
	IpT_Address		dest_addr;
	int				tos_type;
	int				msg;
	} UmtsT_Gtp_Iface_Info;

/* GTP: GTP tunnel info.							*/
typedef struct
	{
	IpT_Address					dest_ip_address;		/* Corresponds to the UE/SGSN node.			*/	
	IpT_Address					end_point_ip_address;	/*  Corresponds to the GSN node. 			*/
	OmsT_Buffer_Handle			tx_buffer;
	OmsT_Buffer_Handle			rx_buffer;			 	/* Needed to keep GTP in-sequence delivery. */
	Boolean						active;					/* Indicates if the tunnel has been 		*/
														/* activated.								*/
	int							counter_n3;				/* Counts the number of GTP sigaling 		*/
														/* requests.								*/
	Evhandle					response_timer_t3;		/* Control the maximum time GTP will wait	*/
														/* for a response before retransmittion a 	*/
														/* request.									*/
	Boolean						standby;				/* Used to indicate that the tunnel is under*/
														/* activation process.						*/
	int							tos;
	char						teid [UMTSC_TEID_STR_SIZE];	/* Stores the TEID associated with this */
															/* tunnel.								*/
	int							comm_dir;
	} UmtsT_Gtp_Tunnel_Record;

/* GTP Parameters structure.						*/
typedef struct UmtsT_Gtp_Params_Info
	{
	double		max_t3_response_delay;
	int			max_n3_counter_requests;
	int			max_buffer_size;
	double		processing_delay;
	int			max_pdp_context;
	} UmtsT_Gtp_Params_Info;

/** Function prototypes.					**/	
void						umts_gtp_support_ggsn_init (IpT_Rte_Module_Data* module_data);
Boolean						umts_gtp_support_ggsn_discover (Objid node_objid);
void						umts_gtp_support_module_info_get (Objid *gtp_objid, int *input_strm, int *output_strm);
void						umts_gtp_support_iface_ici_uninstall (void);
void						umts_gtp_support_iface_ici_create_install (int rem_addr, int dest_addr, int tos_type, int msg);
UmtsT_Gtp_Iface_Info*		umts_gtp_support_iface_ici_infromation_field_create (int rem_addr, int dest_addr, int tos_type, int msg);
void						umts_gtp_support_command_send (int gtp_msg, IpT_Address ue_addr, int qos_type, int end_point_address, int status, UmtsT_Comm_Direction comm_dir, int cause, Objid dest_layer_objid);
Boolean						umts_gtp_support_hlr_entry_find (IpT_Address ip_address);
void						umts_gtp_support_gtp_pdu_send (Packet *pkptr, Objid gtp_objid);

#if defined (__cplusplus)
}
#endif
/* Endif for protection against multiple includes. */
#endif /* _GTP_SUPPORT_H_INCLUDED_ */
