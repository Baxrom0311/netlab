/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/haipe_support.h (26437 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/*********************************************************************/
/**																	**/
/** Filename: 		haipe_support.h									**/
/**																	**/
/** Purpose:		Internal definitions file for all HAIPE(R)		**/
/**					code and procedures.							**/
/**																	**/
/*********************************************************************/

/*********************************************************************/
/** 																**/
/** "HAIPE" and the "HAIPE" design are trademarks of the National	**/
/** Security Agency, an agency of the United States Government and	**/
/** used with permission.											**/
/**																	**/
/*********************************************************************/

/****************************************/
/* 	     Copyright (c) 2006-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/


#ifndef HDR_HAIPE_SUPPORT_H
#define HDR_HAIPE_SUPPORT_H




/**********************/
/***** DIRECTIVES *****/
/**********************/

#include <ip_rte_support.h>
#include <ip_cmn_rte_table.h>
#include <prg_bin_hash.h>
#include <prg_string_hash_funcs.h>
#include <oms_ptree.h>
#include <oms_routing_convergence.h>
#include <ike.h>




EXTERN_C_BEGIN




/*********************/
/***** CONSTANTS *****/
/*********************/

/* This constant defines the maximum number of characters that will	*/
/* be used to identify a security policy database entry.			*/
#define HAIPE_SP_ID_MAXSIZE							32

/* This constant defines the maximum number of characters that can	*/
/* be used for an interface name.									*/
#define HAIPE_INTF_NAME_MAXSIZE						48

/* This constant defines the maximum number of characters that will	*/
/* be used to identify a transform suite name.						*/
#define HAIPE_TRANSFORM_NAME_MAXSIZE				32

/* These constants are used to specify certain configurations for	*/
/* the traffic flow security attributes that are available on a		*/
/* node level, and a per-SA basis.									*/
#define HAIPE_TFS_USE_DEFAULT						-3
#define HAIPE_TFS_DISABLED							-2
#define HAIPE_TFS_VARIABLE_LENGTH					-1

/* Specifies a value that pertains to a prefix table entry that has	*/
/* not yet been inserted into any PT.								*/
#define HAIPE_PT_ENTRY_NOT_INSERTED					-1.0

/* Specifies an infinite value for a cost value assigned to a		*/
/* prefix table entry's next hop.									*/
#define HAIPE_PT_ENTRY_INFINITE_COST				-1

/* Specifies a timeout interval of Infinite, which means that a		*/
/* PT entry will not be removed.									*/
#define HAIPE_PT_ENTRY_INFINITE_TIMEOUT				-1

/* Defines a cost value to use when redistributing routes to/from	*/
/* the RIP protocol.  When the cost attributes are configured with	*/
/* this value, the IGP cost/metric provided by/to the RIP protocol	*/
/* will be used during redistribution.  This means that the cost to	*/
/* use is not static and should be based on the value provided by	*/
/* the source (i.e. RIP or HAIPE).									*/
#define HAIPE_METRIC_USE_SOURCE_PROTOCOL			0

/* Specifies the names of global attributes that can be configured	*/
/* to modify the default number of log messages printed to the DES	*/
/* log during simulation.  If these attributes are not set or found	*/
/* then the default values will be used.							*/
#define HAIPE_CONF_LOG_LIMIT_ATTRIBUTE				"HAIPE Configuration Log Message Limit"
#define HAIPE_PROTO_LOG_LIMIT_ATTRIBUTE				"HAIPE Protocol Log Message Limit"

/* Specifies the maximum number of log messages that will be printed*/
/* to the DES log for each log type.  These will be used by all		*/
/* HAIPE related protocols (i.e. HIKE, GDC).						*/
#define HAIPE_CONF_DEFAULT_LOG_LIMIT				25
#define HAIPE_PROTO_DEFAULT_LOG_LIMIT				25




/***************************/
/***** DATA STRUCTURES *****/
/***************************/

/* Enumerated type that is used by client's of this package to		*/
/* determine whether HAIPE processing was successful, or whether	*/
/* the packet should be processed like a normal packet.				*/
typedef enum HAIPE_Process_Status
	{
	HAIPE_Process_Invalid				= -1,
	HAIPE_Process_Success 				= 0,
	HAIPE_Process_Normal_Cont			= 1
	} HAIPE_Process_Status;

/* Enumerated type that defines which version of the HAIPE spec		*/
/* should be modeled for a particular device.						*/
typedef enum HAIPE_Version
	{
	HAIPE_Version_Invalid				= -1,
	HAIPE_Version_1_3_5					= 0,
	HAIPE_Version_3_0					= 1,
	HAIPE_Version_3_1					= 2
	} HAIPE_Version;

/* Enumerated type that defines which packet format version is		*/
/* being used for a particular packet.  Each time the HAIPE packet	*/
/* structure is changed, a new packet type will be created and a new*/
/* type will be configured here.									*/
typedef enum HAIPE_Packet_Version
	{
	HAIPE_Packet_Version_Invalid		= -1,
	HAIPE_Packet_Version_1_3_5			= 0,
	HAIPE_Packet_Version_3_0			= 1
	} HAIPE_Packet_Version;

/* Enumerated type that is used for identifying the RIP				*/
/* configuration for a HAIPE device.								*/
typedef enum HAIPE_RIP_Mode
    {
	HAIPE_RIP_Mode_Invalid				= -1,
    HAIPE_RIP_Mode_Disabled				= 0,
    HAIPE_RIP_Mode_Passive				= 1,
    HAIPE_RIP_Mode_Active				= 2
    } HAIPE_RIP_Mode;

/* Enumerated type that is used for identifying the IGMP			*/
/* configuration for a HAIPE device.								*/
typedef enum HAIPE_IGMP_Mode
    {
	HAIPE_IGMP_Mode_Invalid				= -1,
    HAIPE_IGMP_Mode_Disabled			= 0,
    HAIPE_IGMP_Mode_Proxy				= 1,
    HAIPE_IGMP_Mode_Host				= 2
    } HAIPE_IGMP_Mode;

/* Enumerated type that is used for identifying the HAIPE Peer		*/
/* Discovery protocol configured for a HAIPE device.				*/
typedef enum HAIPE_Discovery_Protocol
	{
	HAIPE_Discovery_Protocol_Invalid	= -1,
	HAIPE_Discovery_Protocol_Disabled	= 0,
	HAIPE_Discovery_Protocol_GDC		= 1
	} HAIPE_Discovery_Protocol;

/* Enumerated type that is used for identifying the direction of	*/
/* a particular Security Association.								*/
typedef enum HAIPE_SA_Direction
	{
	HAIPE_SA_Direction_Invalid			= -1,
	HAIPE_SA_Direction_Inbound			= 0,
	HAIPE_SA_Direction_Outbound			= 1
	} HAIPE_SA_Direction;

/* Enumerated type that defines the types of interfaces that are	*/
/* available for a HAIPE interface.									*/
typedef enum HAIPE_Interface_Type
	{
	HAIPE_Interface_Type_Invalid		= -1,
	HAIPE_Interface_Type_Cipher_Text	= 0,
	HAIPE_Interface_Type_Plain_Text		= 1,
	HAIPE_Interface_Type_Local			= 2
	} HAIPE_Interface_Type;

/* Enumerated type that is used to define the available actions for	*/
/* each SPD entry.													*/
typedef enum HAIPE_SPD_Action
	{
	HAIPE_SPD_Action_Invalid			= -1,
	HAIPE_SPD_Action_Discard			= 0,
	HAIPE_SPD_Action_Protect			= 1
	} HAIPE_SPD_Action;

/* Enumerated type that defines the types of encryption algorithms	*/
/* that can be configured for a particular Transform.				*/
typedef enum HAIPE_Encryption_Algorithm
	{
	HAIPE_Encryption_Algorithm_Invalid	= -1,
	HAIPE_Encryption_Algorithm_MEDLEY	= 0,
	HAIPE_Encryption_Algorithm_BATON	= 1,
	HAIPE_Encryption_Algorithm_AES		= 2
	} HAIPE_Encryption_Algorithm;

/* Enumerated type that defines the types of integrity algorithms	*/
/* that can be configured for a particular transform.				*/
typedef enum HAIPE_Integrity_Algorithm
	{
	HAIPE_Integrity_Algorithm_Invalid	= -1,
	HAIPE_Integrity_Algorithm_BIP32		= 0,
	HAIPE_Integrity_Algorithm_GCM_128	= 1,
	HAIPE_Integrity_Algorithm_GCM_96	= 2,
	HAIPE_Integrity_Algorithm_GCM_64	= 3,
	HAIPE_Integrity_Algorithm_GCM_32	= 4,
	HAIPE_Integrity_Algorithm_GCM_0		= 5
	} HAIPE_Integrity_Algorithm;

/* Enumerated type that defines the ESP modes that can be configured*/
/* for a particular transform.										*/
typedef enum HAIPE_ESP_Mode
	{
	HAIPE_ESP_Mode_Invalid				= -1,
	HAIPE_ESP_Mode_v3_Tunnel			= 0,
	HAIPE_ESP_Mode_v3_Transport			= 1,
	HAIPE_ESP_Mode_Tunnel				= 2
	} HAIPE_ESP_Mode;

/* Enumerated type that is used to define the available types that	*/
/* are available for a particular Security Association.  It is used	*/
/* to determine how the key is negotiated.							*/
typedef enum HAIPE_SA_Type
	{
	HAIPE_SA_Type_Invalid				= -1,
	HAIPE_SA_Type_Manual				= 0,
	HAIPE_SA_Type_HAIPE_IKE				= 1
	} HAIPE_SA_Type;

/* Enumerated type that defines the configuration for the ECN		*/
/* Bypass capability for a particular security association.			*/
typedef enum HAIPE_ECN_Bypass_Status
	{
	HAIPE_ECN_Bypass_Status_Invalid		= -1,
	HAIPE_ECN_Bypass_Status_Disabled	= 0,
	HAIPE_ECN_Bypass_Status_Enabled_CN	= 1,
	HAIPE_ECN_Bypass_Status_Enabled_AC	= 2
	} HAIPE_ECN_Bypass_Status;

/* Enumerated type to define configuration for DF bit bypass for	*/
/* a particular security association.						       	*/
typedef enum HAIPE_DF_Bypass_Status
	{
	HAIPE_DF_Bypass_Status_Invalid		= -1,
	HAIPE_DF_Bypass_Status_Clear		=  0,
	HAIPE_DF_Bypass_Status_Set			=  1,
	HAIPE_DF_Bypass_Status_Bypass		=  2
	} HAIPE_DF_Bypass_Status;

/* Enumerated type to define the type of enclave prefix table entry	*/
/* a particular Next Hop entry data structure pertains to.			*/
typedef enum HAIPE_Next_Hop_Entry_Source
	{
	HAIPE_Next_Hop_Entry_Source_Invalid	= -1,
	HAIPE_Next_Hop_Entry_Source_Manual	= 0,
	HAIPE_Next_Hop_Entry_Source_Direct	= 1,
	HAIPE_Next_Hop_Entry_Source_RIP		= 2,
	HAIPE_Next_Hop_Entry_Source_GDC		= 3
	} HAIPE_Next_Hop_Entry_Source;

/* Enumerated type used by HAIPE to define the type of packet it	*/
/* is processing.													*/
typedef enum HAIPE_Packet_Type
	{
	HAIPE_Packet_Type_Invalid			= -1,
	HAIPE_Packet_Type_Data				= 0,
	HAIPE_Packet_Type_RIP				= 1,
	HAIPE_Packet_Type_IGMP				= 2,
	HAIPE_Packet_Type_IKE				= 3,
	HAIPE_Packet_Type_GDC				= 4,
	HAIPE_Packet_Type_PDUN				= 5
	} HAIPE_Packet_Type;

typedef struct HAIPE_Config_Info	HAIPE_Config_Info;

/* This data structure defines the format of the PEPT entry timeout	*/
/* callback function.  This function can be passed to the PEPT		*/
/* entry remove function.											*/
typedef Boolean							(* HAIPE_PT_Entry_Timeout_Callback) (HAIPE_Config_Info*,
																			 InetT_Address_Range,
																			 InetT_Address,
																			 InetT_Address,
																			 HAIPE_Next_Hop_Entry_Source);

/* Data structure that contains all of the stat handles for a		*/
/* single HAIPE device.												*/
typedef struct HAIPE_Stat_Info
	{
	Stathandle							encrypt_delay_stathandle;
	Stathandle							decrypt_delay_stathandle;
	Stathandle							encrypt_buffer_stathandle;
	Stathandle							decrypt_buffer_stathandle;
	Stathandle							encrypted_pkts_sent_stathandle;
	Stathandle							encrypted_bits_sent_stathandle;
	Stathandle							encrypted_pkts_rcvd_stathandle;
	Stathandle							encrypted_bits_rcvd_stathandle;
	Stathandle							encrypted_pkts_drop_stathandle;
	Stathandle							encrypted_bits_drop_stathandle;
	Stathandle							decrypted_pkts_sent_stathandle;
	Stathandle							decrypted_bits_sent_stathandle;
	Stathandle							decrypted_pkts_rcvd_stathandle;
	Stathandle							decrypted_bits_rcvd_stathandle;
	Stathandle							decrypted_pkts_drop_stathandle;
	Stathandle							decrypted_bits_drop_stathandle;
	Stathandle							pdun_pkts_sent_stathandle;
	Stathandle							pdun_bits_sent_stathandle;
	Stathandle							pdun_pkts_rcvd_stathandle;
	Stathandle							pdun_bits_rcvd_stathandle;

	/* These are used to compute background traffic impact.			*/
	OmsT_Bgutil_Routed_State*			bgutil_encrypted_sent_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_encrypted_received_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_encrypted_dropped_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_decrypted_sent_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_decrypted_received_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_decrypted_dropped_state_ptr;
	double								encrypted_sent_last_stat_update_time;
	double								encrypted_received_last_stat_update_time;
	double								encrypted_dropped_last_stat_update_time;
	double								decrypted_sent_last_stat_update_time;
	double								decrypted_received_last_stat_update_time;
	double								decrypted_dropped_last_stat_update_time;
	} HAIPE_Stat_Info;

/* Data structure that contains all of the stat handles for a		*/
/* single HAIPE SA.													*/
typedef struct HAIPE_SA_Stat_Info
	{
	Stathandle							encrypted_pkts_sent_stathandle;
	Stathandle							encrypted_bits_sent_stathandle;
	Stathandle							encrypted_pkts_rcvd_stathandle;
	Stathandle							encrypted_bits_rcvd_stathandle;
	Stathandle							encrypted_pkts_drop_stathandle;
	Stathandle							encrypted_bits_drop_stathandle;
	Stathandle							decrypted_pkts_sent_stathandle;
	Stathandle							decrypted_bits_sent_stathandle;
	Stathandle							decrypted_pkts_rcvd_stathandle;
	Stathandle							decrypted_bits_rcvd_stathandle;
	Stathandle							decrypted_pkts_drop_stathandle;
	Stathandle							decrypted_bits_drop_stathandle;

	/* These are used to compute background traffic impact.			*/
	OmsT_Bgutil_Routed_State*			bgutil_encrypted_sent_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_encrypted_received_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_encrypted_dropped_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_decrypted_sent_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_decrypted_received_state_ptr;
	OmsT_Bgutil_Routed_State*			bgutil_decrypted_dropped_state_ptr;
	double								encrypted_sent_last_stat_update_time;
	double								encrypted_received_last_stat_update_time;
	double								encrypted_dropped_last_stat_update_time;
	double								decrypted_sent_last_stat_update_time;
	double								decrypted_received_last_stat_update_time;
	double								decrypted_dropped_last_stat_update_time;
	} HAIPE_SA_Stat_Info;

/* Data structure that hold all relevant information for a single	*/
/* security policy database entry.									*/
typedef struct HAIPE_SP_Info
	{
	char								spd_id [HAIPE_SP_ID_MAXSIZE];
	IpT_Acl_List*						spd_acl_lptr;
	PrgT_Bin_Hash_Table*				sa_outbound_hash_ptr;
	List*								outbound_transform_lptr;
	} HAIPE_SP_Info;

/* Data structure that holds a single PEPT prefix entry.  This		*/
/* represents the data structure that is found in the OMS ptree for	*/
/* a particular network prefix.  The information about the HAIPE	*/
/* that is fronting for the prefix is contained in the list of next	*/
/* hops for the prefix entry.										*/
typedef struct HAIPE_Prefix_Table_Entry
	{
	struct HAIPE_Enclave_Prefix_Table*	parent_prefix_table_ptr;
	InetT_Address_Range 				dest_addr_range;
	List*								next_hop_lptr;
	int									rip_redistributed_cost;
	} HAIPE_Prefix_Table_Entry;

/* Data structure that holds a single PEPT next hop entry.  Each	*/
/* next hop to reach a particular prefix will have its own data		*/
/* structure, and the information in the structure will determine	*/
/* the preference of this next hop to others.						*/
typedef struct HAIPE_Next_Hop_Entry
	{
	HAIPE_Prefix_Table_Entry*			parent_pt_entry_ptr;
	HAIPE_Next_Hop_Entry_Source			source;
	InetT_Address 						next_hop_pt_address;
	InetT_Address 						next_hop_ct_address;
	int									admin_cost;
	double								insert_time;
	Evhandle							timeout_evhandle;
	HAIPE_PT_Entry_Timeout_Callback		timeout_func;
	} HAIPE_Next_Hop_Entry;

/* Data structure that hold a single IP multicast address mapping.	*/
/* It is possible for there to be multiple PT multicast addresses	*/
/* that map to a single CT multicast address.						*/
typedef struct HAIPE_Multicast_Mapping_Info
	{
	HAIPE_SA_Direction					direction;
	List*								pt_multicast_address_lptr;
	InetT_Address						ct_multicast_address;
	} HAIPE_Multicast_Mapping_Info;

/* Data structure that hold all relevant information for a single	*/
/* Transform configuration.  This will be used by the global and	*/
/* the node level configuration.									*/
typedef struct HAIPE_Transform_Info
	{
	char								transform_id [HAIPE_TRANSFORM_NAME_MAXSIZE + 8];
	List*								outbound_sp_info_lptr;
	List*								inbound_sp_info_lptr;
	HAIPE_Encryption_Algorithm			encrypt_algorithm;
	HAIPE_Integrity_Algorithm			integrity_algorithm;
	int									block_size;
	HAIPE_ESP_Mode						esp_mode;
	double								encrypt_delay;
	double								decrypt_delay;
	int									sample_pkt_size;
	int									icv_overhead;
	} HAIPE_Transform_Info;

/* Data structure that hold all relevant information for a single	*/
/* security association.											*/
typedef struct HAIPE_SA_Info
	{
	HAIPE_Transform_Info*				transform_info_ptr;
	HAIPE_SA_Direction					direction;
	HAIPE_SA_Type						type;
	int									spi;
	int 								tfs;
	int									path_mtu;
	InetT_Address						peer_address;
	Boolean								tos_bypass;
 	Boolean								dscp_bypass;
	List*								valid_codes_lptr;
	HAIPE_ECN_Bypass_Status				ecn_bypass;
	HAIPE_DF_Bypass_Status				df_bypass;
	List*								sp_info_lptr;
	InetT_Address						topo_src_pt_address;
	InetT_Address						topo_dest_pt_address;
	Boolean								transmit_pdun;
	Boolean								wildcard;
	Boolean								ike_running;
	Boolean								tek_exists;
	Boolean								authenticated;
	HAIPE_SA_Stat_Info					stat_handles;
	Boolean								stats_registered;
	} HAIPE_SA_Info;

/* Data structure that defines an enclave prefix table.  This will	*/
/* used to implement the Peer Enclave Prefix Table (PEPT) as well as*/
/* the Local Enclave Prefix Table (LEPT) for a single HAIPE device.	*/
typedef struct HAIPE_Enclave_Prefix_Table
	{
	HAIPE_Config_Info*					parent_haipe_info_ptr;
	OmsT_Ptree*							ptree_ptr;
	int									num_entries;
	HAIPE_Prefix_Table_Entry*			default_route_entry_ptr;
	OmsT_Convergence_Object_Type		oms_protocol;
	OmsT_Convergence_Handle				convergence_handle;
	} HAIPE_Enclave_Prefix_Table;

/* Fow now, implement the Multicast Mapping Table as a binary hash.	*/
typedef PrgT_Bin_Hash_Table				HAIPE_Mcast_Mapping_Table;

/* Data structure that hold all relevant HAIPE information for		*/
/* each configured interface.										*/
typedef struct HAIPE_Interface_Info
	{
	char								intf_name [HAIPE_INTF_NAME_MAXSIZE];
	HAIPE_Interface_Type				type;
	InetT_Address						default_next_hop_address;
	IpT_Interface_Info*					ip_intf_info_ptr;
	List*								spd_lptr;
	} HAIPE_Interface_Info;

/* Data structure to store the info to be passed to the outbound	*/
/* HAIPE processing function call.									*/
typedef struct HAIPE_Processing_State_Info
	{
	struct IpT_Rte_Module_Data*			module_data_ptr;
	Packet*								pkptr;
	double								insertion_time;
	HAIPE_SA_Info*						sa_ptr;
	IpT_Protocol_Type					ip_protocol;

	/** Used only for inbound processing **/
	int									ce_bit;
	int									ect_bit;

	/** Used only for outbound processing **/
	IpT_Dgram_Fields*					pk_fd_ptr;
	int									tfs_padding;
	int									crypto_padding;
	int									icv_size;
	InetT_Address* 						ct_dest_address;
	InetT_Address						src_addr;
	} HAIPE_Processing_State_Info;

/* Data structure to hold the ECN hash table entry for the			*/
/* congestion notification option.									*/
typedef struct HAIPE_ECN_CE_Hash_Entry
	{
	int									CE;
	int									ECT;
	} HAIPE_ECN_CE_Hash_Entry;

/* Data structure to hold information that is passed within a HAIPE	*/
/* packet to allow for faster processing on the inbound side of the	*/
/* connection.														*/
typedef struct HAIPE_Pkt_Encryption_Info
	{
	int									spi;
	HAIPE_Packet_Version				pkt_version;
	HAIPE_Transform_Info*				encrypt_transform_info_ptr;

	/* This field is used exclusively for Transport Mode traffic.	*/
	IpT_Protocol_Type					ip_protocol;
	} HAIPE_Pkt_Encryption_Info;

/* Data structure that is used to store all of the configured		*/
/* HAIPE node attributes.											*/
struct HAIPE_Config_Info
	{
	Objid								node_objid;
	HAIPE_Version						version;
	int									default_tfs;
	HAIPE_RIP_Mode						rip_mode;
	int									rip_imported_cost;
	int									rip_advertised_cost;
	HAIPE_IGMP_Mode						igmp_mode;
	double								igmp_host_mode_join_time;
	IKE_Version							ike_version;
	HAIPE_Discovery_Protocol			discovery_protocol;
	List*								interface_info_lptr;
	PrgT_Bin_Hash_Table*				sad_hash_ptr;
	HAIPE_Enclave_Prefix_Table*			local_prefix_table_ptr;
	HAIPE_Enclave_Prefix_Table*			peer_prefix_table_ptr;
	HAIPE_Mcast_Mapping_Table*			mcast_mapping_table_ptr;
	HAIPE_Mcast_Mapping_Table*			global_mcast_mapping_table_ptr;
	PrgT_String_Hash_Table*				transform_config_hash_ptr;
	PrgT_String_Hash_Table*				global_transform_config_hash_ptr;
	Sbhandle							inbound_reassembly_buf_handle;

	/* These are specific to the encryption/decryption buffers.		*/
	int									encrypt_buffer_size;
	int									decrypt_buffer_size;
	int									current_encrypt_buffer_size;
	int									current_decrypt_buffer_size;
	double								next_encrypt_time_available;
	double								next_decrypt_time_available;

	/* These are specific to statistics.							*/
	HAIPE_Stat_Info						stat_handles;
	int									next_avail_sa_stat_index;
	List*								lept_export_time_lptr;
	List*								pept_export_time_lptr;
	List*								sad_export_time_lptr;

	/* These are used for interfacing with other modules.			*/
	Boolean								ike_active;
	Objid								ike_objid;
	Boolean								discovery_active;
	Objid								gdc_objid;
	Prohandle							gdc_client_prohandle;
	Boolean								rip_active;
	Objid								rip_objid;
	Prohandle							rip_prohandle;
	IpT_Rte_Proc_Id						haipe_routeproc_id;
	IpT_Cmn_Rte_Table*					ip_route_table_ptr;
	};

/**************************************/
/***** PUBLIC FUNCTION PROTOTYPES *****/
/**************************************/

/***** API USED BY IP *****/
void									haipe_support_initialization (struct IpT_Rte_Module_Data* iprmd_ptr);

void									haipe_support_final_initialization (struct IpT_Rte_Module_Data* iprmd_ptr);

Boolean									haipe_support_is_device_haipe_gateway (Objid node_id);

HAIPE_Process_Status					haipe_support_process_packet (struct IpT_Rte_Module_Data* iprmd_ptr,
																	  Packet* pkptr,
																	  int input_stream);

void									haipe_support_process_redistributed_route (struct IpT_Rte_Module_Data* iprmd_ptr,
																				   IpT_Redist_Ici_Info* redist_info_ptr);


/***** SAD API *****/
HAIPE_Interface_Info*					haipe_support_get_interface_from_type (HAIPE_Config_Info* haipe_info_ptr,
																			   HAIPE_Interface_Type intf_type);

HAIPE_SA_Info*							haipe_support_find_security_association (HAIPE_Config_Info* haipe_info_ptr,
																				 int spi_index,
																				 HAIPE_SA_Direction sa_direction);

HAIPE_SA_Info*							haipe_support_create_security_association (int spi,
																				   HAIPE_SA_Direction direction,
																				   HAIPE_SA_Type type,
																				   InetT_Address peer_address);

void									haipe_support_copy_policies_to_security_association (List* haipe_sp_info_lptr,
																							 HAIPE_SA_Info* haipe_sa_info_ptr);

void									haipe_support_add_security_association (HAIPE_Config_Info* haipe_info_ptr,
																				HAIPE_SA_Info* haipe_sa_info_ptr);

void									haipe_support_remove_security_association (HAIPE_Config_Info* haipe_info_ptr,
																				   int spi);

void									haipe_support_destroy_security_association (HAIPE_SA_Info* haipe_sa_info_ptr);

int										haipe_support_generate_spi (Boolean avoid_collisions);


/***** PEPT API *****/
Boolean									haipe_support_pept_entry_add (HAIPE_Config_Info* haipe_info_ptr,
																	  InetT_Address_Range dest_addr_range,
																	  InetT_Address peer_pt_address,
																	  InetT_Address peer_ct_address,
																	  int admin_cost,
																	  double timeout_interval,
																	  HAIPE_PT_Entry_Timeout_Callback timeout_func,
																	  HAIPE_Next_Hop_Entry_Source source);

Boolean									haipe_support_pept_entry_remove (HAIPE_Config_Info* haipe_info_ptr,
																		 InetT_Address_Range dest_addr_range,
																		 InetT_Address peer_pt_address,
																		 InetT_Address peer_ct_address,
																		 HAIPE_Next_Hop_Entry_Source source);

int										haipe_support_pept_size (HAIPE_Config_Info* haipe_info_ptr);

HAIPE_Prefix_Table_Entry*				haipe_support_pept_access (HAIPE_Config_Info* haipe_info_ptr,
																   int entry_index);

/***** LEPT API *****/
Boolean									haipe_support_lept_entry_add (HAIPE_Config_Info* haipe_info_ptr,
																	  InetT_Address_Range dest_addr_range,
																	  InetT_Address next_hop_address,
																	  int admin_cost,
																	  HAIPE_Next_Hop_Entry_Source source);
Boolean									haipe_support_lept_entry_remove (HAIPE_Config_Info* haipe_info_ptr,
																		 InetT_Address_Range dest_addr_range,
																		 InetT_Address next_hop_address,
																		 HAIPE_Next_Hop_Entry_Source source);
int										haipe_support_lept_size (HAIPE_Config_Info* haipe_info_ptr);

HAIPE_Prefix_Table_Entry*				haipe_support_lept_access (HAIPE_Config_Info* haipe_info_ptr,
																   int entry_index);


/***** API USED BY GLOBAL CONFIG NODES *****/
PrgT_String_Hash_Table*					haipe_support_transform_config_attribute_read (Objid transform_comp_objid,
																					   HAIPE_Config_Info* haipe_info_ptr,
																					   Boolean global_config);

void									haipe_support_global_transform_config_register (PrgT_String_Hash_Table* global_config_hash_ptr);

HAIPE_Mcast_Mapping_Table*				haipe_support_multicast_mapping_table_attribute_read (Objid mcast_mapping_table_comp_objid,
																							  Boolean global_confi);

void									haipe_support_global_multicast_mapping_table_register (HAIPE_Mcast_Mapping_Table* global_mapping_table_ptr);


/***** MISC *****/
Objid									haipe_support_peer_hname_to_objid (const char* peer_name_str);

Boolean									haipe_support_peer_objid_to_address_info (Objid peer_haipe_objid,
																				  InetT_Address* peer_pt_address_ptr,
																				  InetT_Address* peer_ct_address_ptr);

int										haipe_support_pt_entry_best_cost_get (HAIPE_Prefix_Table_Entry* haipe_pt_entry_ptr);

OMSC_EXPORT void						haipe_support_bgutil_tracer_segment_func (OmsT_Tracer_Segm_Info* segm_info_ptr,
																				  double old_pps,
																				  double old_bps,
																				  double overhead,
																				  double cell_size,
																				  double min_segm_size,
																				  void* info_ptr);


EXTERN_C_END


#endif /* HDR_HAIPE_SUPPORT_H */
