/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/manet_tora_imep.h (6240 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* manet_tora_imep.h */
/* MANET TORA/IMEP model related functions and constants. */

/****************************************/
/* 	     Copyright (c) 1987-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef HDR_MANET_TORA_IMEP_H
#define HDR_MANET_TORA_IMEP_H

#include "opnet.h"
#include "ip_support.h"
#include "ip_rte_support.h"

#define		ToraC_Max_Domain_Node_Num	256
#define		ToraC_Router_ID_Auto_Assigned	-1
/* IMEP specification (now expired) does not specify a particular address.	*/
/* Use 224.0.0.200 since it is currently unassigned.						*/
#define 	ALL_IMEP_ROUTERS "224.0.0.200"

extern InetT_Address	InetI_Imep_Mcast_Addr;
extern IpT_Address		IpI_Imep_Mcast_Addr;

/* ### Simulation wide global variables */
extern Pmohandle 	global_imep_header_fields_pmohandle;
extern Anvid 		Tora_ImepI_Anvid;
extern Boolean 		tora_animation_requested;
extern int			tora_animation_refresh_interval;
extern int			tora_animated_dest_rid;
extern Boolean 		global_flag_single_ulp;
extern Objid 		Imep_Subnet_Objid;
extern List*		global_tora_node_lptr;

/* ### Enumerations ### */
/* Communication type between TORA and the manager proc. */
typedef	enum ToraC_Invocation_Code
	{
	ToraC_Invocation_Code_Undefined,
	ToraC_Invocation_Code_Destination,
	ToraC_Invocation_Code_Control_PK,
	ToraC_Invocation_Code_IP_PK,
	ToraC_Invocation_Code_Link_Status_Change
	}
ToraC_Invocation_Code;

/* Enum lists the packet type field in the IMEP */
/* packet */
typedef enum ImepC_Packet_Type
	{
	ImepC_Packet_Type_Beacon,
	ImepC_Packet_Type_Echo,
	ImepC_Packet_Type_Ack,
	ImepC_Packet_Type_Newcolor,
	ImepC_Packet_Type_Data
	} 
ImepC_Packet_Type;

/* Enum lists the codes which is set by ToraImep Manager */
/* when invoking IMEP */
typedef enum ToraImepMgrC_Invocation_Code
	{
	ToraImepMgrC_Invocation_Code_Pk_From_Imep_For_IP,
	ToraImepMgrC_Invocation_Code_Pk_From_Imep_For_ULP,
	ToraImepMgrC_Invocation_Code_Pk_From_Tora_For_IP,
	ToraImepMgrC_Invocation_Code_Pk_From_Tora_For_IMEP,
	ToraImepMgrC_Invocation_Code_Pk_From_Mgr,
	ToraImepMgrC_Invocation_Code_Link_Status_Update
	}
ToraImepMgrC_Invocation_Code;

/* Enum lists the modes in which the ULP can request data */
/* delivery from IMEP */
typedef enum ImepC_Transport_Mode
	{
	ImepC_Transport_Mode_Reliable,
	ImepC_Transport_Mode_Unreliable
	}
ImepC_Transport_Mode;

/* Enum lists the modes in which the ULP can request connectivity */
/* information from IMEP */
typedef enum ImepC_Update_Mode
	{
	ImepC_Update_Mode_Connection,
	ImepC_Update_Mode_Link
	}
ImepC_Update_Mode;

/* Enum lists the protocol names -- used in the registration with IMEP */
typedef enum ImepC_Protocol
	{
	ImepC_Protocol_Reserved,
	ImepC_Protocol_Tora
	}
ImepC_Protocol;

typedef enum LinkState
	{		
	ImepC_LinkState_Unknown,
	ImepC_LinkState_Up,
	ImepC_LinkState_Down
	}
LinkState;

/* ### Structure definitions ### */

/* Structure populated by ULP when registering with IMEP */
typedef struct
	{
	Prohandle pro_handle;
	ImepC_Transport_Mode ulp_transport_mode;
	ImepC_Update_Mode ulp_update_mode;
	ImepC_Protocol ulp_protocol;
	}
ImepT_Ulp_Register_Struct;

/* Structure passed from ToraImepMgr to Imep during invocation */
/* Note that the ulp_register_struct will be NULL during non - */
/* - registration related invocations.						   */
typedef struct
	{
	ToraImepMgrC_Invocation_Code code;
	Packet*						 pk_ptr;
	int							 m_router_id;
	LinkState					 link_state;
	}
ToraImepMgrT_Invocation_Struct;

/* Structure for the ACK list elements */
typedef struct
	{
	int source_rt_id;
	int color_ack;
	int seq_number_ack;
	}
ImepT_Ack_Elem_Struct;

/* Structure for the imep_packet header field */
typedef struct
	{
	int version;
	int color;
	int	seq_number;
	int message_length;
	int rtr_id;
	IpT_Address source_ip_address;
	ImepC_Packet_Type packet_type;
	/* This ack list can be used for each IP packet since */
	/* the only ULP (TORA) is always broadcasting to all  */
	/* the neighbors hence retransmission involves the 	  */
	/* packet.	*/
	List* ack_list;
	ImepT_Ack_Elem_Struct*	ack_info_ptr;
	} 
ImepT_Header_Fields_Struct;

/* Structure that contains object information obtained from */
/* the ULP.												    */
typedef struct
	{
	int protocol;
	List* acknowledgement_list;
	int object_length;
	int sequence_number;
	}
ImepT_Ulp_Data_Struct;

/* Structure shared between TORA and the manager proc. */
typedef	struct ToraT_Invocation_Info
	{
	ToraC_Invocation_Code	code;
	IpT_Address				address;
	IpT_Address				net_mask;
	IpT_Address				lan_addr;
	IpT_Address_Range*		lan_addr_range_ptr;
	Packet*					pk_ptr;
	Prohandle				parent_phndl;
	int						ip_flush_time;
	int						destination_rid;
	int						neighbor_rid;
	LinkState				link_state;
	IpT_Cmn_Rte_Table*		ip_rte_table;
	}
ToraT_Invocation_Info;

/* Structure to hold global TORA proc info. */
typedef struct
	{
	Objid	node_objid;
	Objid	module_objid;
	int		rid;
	IpT_Address		ip_addr;
	IpT_Interface_Info*		lan_intf_info_ptr;
	int		mgr_pro_id;
	int		imep_pro_id;
	int 	stream_from_tora_interface;
	}
ToraT_Topo_Struct;


/* ### Function Prototypes */
void	tora_imep_sup_router_id_assign (int, int, Objid, Objid);
Objid	tora_imep_sup_nd_objid_from_rid (int);
void	imep_allocate_pooled_memory ();
void	manet_imep_disp_message (const char* msg0);

/* Header field copy and destroy procs */
ImepT_Header_Fields_Struct*
imep_packet_header_field_copy (ImepT_Header_Fields_Struct* input_ptr, int size);
void
imep_packet_header_field_destroy (ImepT_Header_Fields_Struct* input_ptr);
void
tora_imep_sup_rid_register (Objid, Objid, int, IpT_Address, IpT_Interface_Info*, int, int, int);
void
tora_imep_sup_packet_deliver (Packet*, Objid);
void
tora_imep_sup_rid_to_ip_addr (int, IpT_Address*);
ToraT_Topo_Struct*
tora_imep_sup_ip_addr_to_rid (int*, IpT_Address);
ToraT_Topo_Struct*
tora_imep_lan_addr_to_router (IpT_Address dest_address);
void
tora_imep_sup_debug_comm_reg (void);
void
tora_imep_support_animation_init ();
void
tora_imep_sup_draw_arrow_by_position (int, int, int, int, 
	int, int, int, Boolean, Andid[], Andid[]);


#endif /* HDR_MANET_TORA_IMEP_H */
