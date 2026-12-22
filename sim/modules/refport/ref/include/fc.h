/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/fc.h (10700 bytes, 351 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_simple_cpu.pr.c and the oms_bgutil cycle.
 */
/** fc.h				               **/
/** Main header file for data structures and definitions **/
/** for Fibre Channel                                    **/


/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_FC_H_INCLUDED_
#define _FC_H_INCLUDED_

/** Include directives.							**/
#include <opnet.h>
#include <oms_pr.h>
#include <oms_gw.h>

#if defined (__cplusplus)
extern "C" {
#endif


#define FC_IFACE_INDEX_ATTR_NAME            "fc_attr_index"

/** 8b/10b Encoding Scheme factors        **/
#define FC_MAC_ENCODING_FACTOR             1.25
#define FC_MAC_DECODING_FACTOR             0.80 
	
/** Timer values                          **/
#define FCC_E_D_TOV                        10     /* 10  seconds */
#define FCC_R_A_TOV                        120    /* 120 seconds */


#define FCC_DOMAIN_INVALID              -1
#define FCC_DOMAIN_PRIVATE              -2 
#define FCC_MAX_LOCAL_DOMAINS			239					

#define LTRACE_FC_ACTIVE                (op_prg_odb_ltrace_active ("fc"))
#define LTRACE_FC_ARM_ACTIVE            (op_prg_odb_ltrace_active ("fc_arm")  || op_prg_odb_ltrace_active ("fc"))
#define LTRACE_FC_MAC_ACTIVE            (op_prg_odb_ltrace_active ("fc_mac")  || op_prg_odb_ltrace_active ("fc"))
#define LTRACE_FC_HUB_ACTIVE            (op_prg_odb_ltrace_active ("fc_hub")  || op_prg_odb_ltrace_active ("fc"))
#define LTRACE_FC_FCIP_ACTIVE           (op_prg_odb_ltrace_active ("fc_fcip") || op_prg_odb_ltrace_active ("fc"))

#define LTRACE_FC_SWITCH_ACTIVE         (op_prg_odb_ltrace_active ("fc_switch") || op_prg_odb_ltrace_active ("fc"))

#define FCC_ADDR_STR_LEN                16

#define FCC_TRANS_CMD_CREATE_CONN       01
#define FCC_TRANS_CMD_DESTROY_CONN      02

#define FCC_SRC_TPAL_ADDR_FD_INDEX      20
#define FCC_DEST_TPAL_ADDR_FD_INDEX     21
#define FCC_SRC_TPAL_PORT_FD_INDEX      22
#define FCC_DEST_TPAL_PORT_FD_INDEX     23

#define FCC_SRC_TOS_FD_INDEX            26

#define FCC_TRANS_ICI_FMT               "fc_trans"
#define FCC_TRANS_ICI_FD_REM_ADDR       "rem_addr"
#define FCC_TRANS_ICI_FD_REM_PORT       "rem_port"
#define FCC_TRANS_ICI_FD_LOC_PORT       "loc_port"
#define FCC_TRANS_ICI_FD_COS            "class_of_service"

#define FCC_FRAME_INSTRM_FD_INDEX		100
#define FCC_FRAME_VIA_GATEWAY_FLAG		101

#define FCC_DEST_INTF_FIRST_CONNECTED	0
#define FCC_DEST_INTF_LEAST_COST		1

/* Different modes in which gateways can work   */
#define FCC_FC_IP_MODE_NONE                -1
#define FCC_FC_IP_MODE_FCIP                0
#define FCC_FC_IP_MODE_IFCP_TRANSPARENT    1
#define FCC_FC_IP_MODE_IFCP_TRANSLATION    2

/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*		 		ENUMERATED TYPES		   */		
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

/* Different types of port or different modes */
/* of operation of the fibre channel port     */
	
typedef enum
    {
	FcC_Port_Type_N          = 0, /* End device port      */
	FcC_Port_Type_NL,             /* End device loop port */
	FcC_Port_Type_F,              /* Fabric port          */
	FcC_Port_Type_FL,             /* Fabric loop port     */
	FcC_Port_Type_E,              /* Expansion port - for inter-switch connections       */
	FcC_Port_Type_Hub_Port,       /* Hub port - for connecting variou devices in a loop  */
	FcC_Port_Type_Invalid
    } FcT_Port_Type;

typedef enum
    {
	FcC_Node_Type_End_Device = 0, /* End device such as server, storage device, HBA */
	FcC_Node_Type_Switch,         /* Fabic Switch                                   */
	FcC_Node_Type_Hub,            /* Hub used in Arbitrated Loop                    */
	FcC_Node_Type_Invalid
    } FcT_Node_Type;

typedef enum
    {
	FcC_Pr_Intrpt_Type_Loop_Access_Gained = 0,	/* Sent when access to the loop is given to a node */
	FcC_Pr_Intrpt_Type_Loop_Access_Surrender,   /* Sent when the node wants to give up the access to the loop */
	FcC_Pr_Intrpt_Type_Tx_Free_To_Send          /* Send when the tx is done sending the packets    */
	} FcT_Pr_Intrpt_Type;


/* The order in which they are defined is important    */
/* as the logic of the program uses the int comparison */
/* DO NOT CHANGE THE ORDER                             */
typedef enum
    {
	FcC_COS_Type_Class1 = 0,	
	FcC_COS_Type_Class2,
	FcC_COS_Type_Class3,
	/* The rest not used for setting up in the packet/ici */
	FcC_COS_Type_Class2_3,
	FcC_COS_Type_All
    } FcT_COS_Type;
	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*		 		Data Structures    		   */		
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

/* The Port Address may sometime be referred to as the Port ID as well */
/* in which case, it is the entire address not just the part of it     */
typedef struct
	{
	int        domain_id;
	int        area_id;
	int        port_id;     /* This also will be the AL_PA for Loop Topology */
	} FcT_Port_Address;

/* This is the entry fo rthe Link-Interface Table */
typedef struct
	{
	Objid 	   	       link_objid;
	Objid  		       interface_objid; /* This is the object ID of the mac module */
	int                interface_index;
	FcT_Port_Type      port_type;
	FcT_Port_Address   port_address;
	int*               zones_arr;      /* list of zones to which this intf belongs */
	int                num_zones;
	} FcT_Link_Iface_Entry;

/* This is an entry fo the global structure which is used */
/* to determine if the addres has been assigned to the    */
/* interface or not.                                      */
typedef struct
	{
	Boolean           visited;
	Objid             intf_objid;
	FcT_Port_Address  port_address;
	} FcT_Intf_Cache_Entry;


/* This is used for the Graph Walk to assign the Port Address to the interface */
typedef struct
	{
	Objid      node_objid;
	Objid      intf_objid; /* This is the object ID of the mac module */
	Objid      link_objid;
	int        intf_index;
	} FcT_Net_Traversal_Object;


/* FcT_Interface_Collection: used to gather results of the network		*/
/* traversal. Stores a list of interfaces that share a common network. 	*/
/* An 'interface' for our purposes is a node-link pair as represented	*/
/* by the FcT_Net_Traversal_Object. Note that the same actual FC inter-	*/
/* face could be represented several times in a collection due to the 	*/
/* fact that it is supported by several physical links. 				*/
typedef struct
	{
	List*					same_net_interface_listptr;
	List*					visited_interface_listptr;
	List*					visited_node_listptr;
	} FcT_Interface_Collection;


/* Entry for the Hub Mapping Table                                      */
typedef struct
	{
	int           incom_intf_index;
	int           outgo_intf_index;
	} FcT_Hub_Map_Table_Entry;


/* Data Structure for holding the port address resolution and mapping   */
/* information.                                                         */
typedef struct
	{
	char*                     name;
	char*                     wwn;
	FcT_Port_Address          address;
	FcT_Port_Type             port_type;
	FcT_Node_Type             node_type;
	int                       status;    /* active or inactive */
	int                       max_ee_credit;
	int                       max_bb_credit;
	int                       ee_credit; /* current value      */
	int                       bb_credit; /* current value      */
	FcT_COS_Type              cos;       /* COS supported by the port */
	} FcT_Port_Arm_Info;


/* Following structures are used by ARM for dealing with the data */
/* packets from the upper layer.                                  */

typedef struct
	{
	Evhandle*       timer_hndl_ptr;
	int             frame_id;
	} FcT_Frame_Timer_Info;

typedef struct
	{
	int              seq_id;
	int              curr_frame_id;
	List*            frame_timer_lptr;
	List*            pkt_lptr;          /* List of new packets */
	List*            pending_pkt_lptr;  /* List of pending packets */
	} FcT_Seq_Info;

typedef struct
	{
	Sbhandle         exch_buf_handle;
	int              exch_id;
	FcT_Seq_Info*    curr_seq_ptr;
	FcT_COS_Type     cos;         /* Class of Service             */
	Boolean          ack_recvd;   /* Only used for Class1 - conn  */
	                              /* establish service            */
	Boolean          started;
	FcT_Port_Address dest_address;
	List*            seq_info_lptr;
	} FcT_Exch_Info;

typedef struct
	{
	List*         buffer_lptr;
	FcT_Port_Address dest_address;
	FcT_Port_Address source_address;
	} FcT_Fabric_Exch_Info;


/* This structure is only used at the receiving end (destination) to discard the */
/* the packets coming from the given source and for the given exchange.          */
typedef struct
	{
	FcT_Port_Address source_address;
	int              exch_id;
	} FcT_Abort_Seq_Info;

/* The following data structure is used by the receiver to keep track of the    */
/* last correct sequence received in case of class 1 and class 2 service.       */
typedef struct
	{
	int              exch_id;
	int              seq_id;
	FcT_Port_Address source_address;
	} FcT_Last_Correct_Seq_Info;

/* The following DS is used by the port to determine if */
/* the port is busy with a class 1 service and if so,   */
/* then what is the destination address of the exch     */
typedef struct
	{
	FcT_Port_Address      source_address;
	FcT_Port_Address      dest_address;
	Boolean               port_busy;
	} FcT_Class1_Connection_Info;

typedef struct
	{
	int                  r_ctl;
	FcT_Port_Address     dest_address;
	int                  first_seq;
	int                  last_seq;
	int                  end_seq;
	int                  end_conn;
	int                  retx_seq;
	int                  abort_seq;
	int                  fill_words;
	int                  seq_id;
	int                  seq_cnt;
	int                  exch_id;
	int                  param;
	} FcT_Pkt_Header_Info;

typedef struct
	{
	Objid				node_objid;
    void*				iface_table_ptr;
	} FcT_Link_Iface_Table_Info;


typedef struct
	{
	char*           rem_addr;
	int             loc_port;
	int             rem_port;
	int             exchange_id;
	int             sequence_id;
	Stathandle      bits_sec_lsh;
	Stathandle      pkts_sec_lsh;
	} FcT_Trans_Conn_Info;


/** Global Variables                     **/
extern FcT_Port_Address FcI_Default_Addr;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _FC_H_INCLUDED_ */





















