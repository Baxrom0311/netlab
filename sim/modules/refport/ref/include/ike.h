/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ike.h (7908 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/*********************************************************************/
/**																	**/
/** Filename: 		ike.h											**/
/**																	**/
/** Purpose:		API that allows for external processes to make	**/
/**					use of the IKE functionality.  This file		**/
/**					contains information that allows for			**/
/** 				communication between external processes and	**/
/**					IKE, as well as for communication internally	**/
/**					within the IKE module (parent->child process	**/
/**					communication).									**/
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


#ifndef HDR_IKE_H
#define HDR_IKE_H




/**********************/
/***** DIRECTIVES *****/
/**********************/

#include <opnet.h>
#include <oms_routing_convergence.h>




EXTERN_C_BEGIN




/*********************/
/***** CONSTANTS *****/
/*********************/

/* This constant defines the listening port to be used for all IKE	*/
/* messages.  Any device that is running IKE will be listening on	*/
/* this port.														*/
#define IKE_LOCAL_UDP_PORT						500

/* These constants are used to identify interrupt codes, which are	*/
/* used to identify what type of interrupt is being issued to IKE.	*/
#define IKE_EXCHANGE_REGISTER_CODE				100
#define IKE_EXCHANGE_INITIATE_CODE				101
#define IKE_ORPHAN_SA_RECOVERY_CODE				102

/* This constant is used when a SPI value is either not known, or	*/
/* is not needed.													*/
#define IKE_SPI_NOT_USED						-1

/* This constant specifies the protocol name for the IKE module in	*/
/* the OMS process registry.  Protocols that wish to discover the	*/
/* IKE process running on the same node should use this constant.	*/
#define IKE_OMS_PROTOCOL_NAME					"ike"

/* These constants define ODB breakpoints and labels.				*/
#define IKE_ODB_TRACE_LABEL						"ike"
#define IKE_ODB_BREAKPOINT_LABEL_COMMAND		"ike_breakpoint_command_proc"
#define IKE_ODB_BREAKPOINT_LABEL_MESSAGE		"ike_breakpoint_message_proc"




/***************************/
/***** DATA STRUCTURES *****/
/***************************/

/* Enumerated type that is used to identify the different versions	*/
/* of IKE.															*/
typedef enum IKE_Version
	{
	IKE_Version_Invalid			= -1,
	IKE_Version_HAIPE			= 0,
	IKE_Version_NumTypes		= 1		/* Must be last. */
	} IKE_Version;


/* Enumerated type that is used by protocols for registering as		*/
/* potential recipients of IKE exchange results.					*/
typedef enum IKE_Client_Protocol
	{
	IKE_Client_Protocol_Invalid		= -1,
	IKE_Client_Protocol_HAIPE		= 0,
	IKE_Client_Protocol_NumTypes	= 1		/* Must be last. */
	} IKE_Client_Protocol;


/* Contains all information that is specific to the IKE module as	*/
/* a whole, and is not specific to any indvidual exchange.			*/
typedef struct IKE_Module_Data
	{
	Objid						module_objid;
	Objid						node_objid;
	Prohandle					pro_handle;
	Boolean						status;
	Boolean						supported_versions [IKE_Version_NumTypes];
	void*						registered_protocols [IKE_Client_Protocol_NumTypes];
	double						timeout_interval;
	int							max_retransmissions;
	double						min_process_destroy_delay;
	
	/* Information that is specific to HAIPE IKE.					*/
	List						orphan_sa_recovery_in_process_list;
	Boolean						sim_efficiency_mode;
	Boolean						include_vendor_id_payload;
	double						message1_delay;
	double						message2_delay;
	double						message3_delay;
	double						message4_delay;
	double						message5_delay;
	double						message6_delay;
	
	/* Specifies UDP module specific information.					*/
	int							udp_local_port;
	Objid						udp_objid;
	Ici*						udp_command_ici_ptr;
	int							udp_instream;
	int							udp_outstream;
	
	/* Specifies all global statistic handles						*/
	Stathandle					gbl_traffic_sent_bps_stathandle;
	Stathandle					gbl_traffic_sent_pps_stathandle;
	Stathandle					gbl_traffic_rcvd_bps_stathandle;
	Stathandle					gbl_traffic_rcvd_pps_stathandle;
	} IKE_Module_Data;


/* Contains all information that is shared between the parent IKE	*/
/* dispatch process, and each child process that is created for a	*/
/* new IKE exchange.												*/
typedef struct IKE_Ptc_Shared_Data
	{
	/* This information is set when the child is created.			*/
	IKE_Module_Data*			module_data_ptr;
	Prohandle					child_prohandle;
	unsigned int				exchange_id;
	IKE_Client_Protocol			client_protocol;
	int							spi_to_delete;
	void*						client_data_ptr;
	Boolean						active;
	
	/* This information is set on a per event basis.				*/
	Packet*						ike_pkptr;
	
	/* Specifies all exchange-specific statistic handles			*/
	Stathandle					traffic_sent_bps_stathandle;
	Stathandle					traffic_sent_pps_stathandle;
	Stathandle					traffic_rcvd_bps_stathandle;
	Stathandle					traffic_rcvd_pps_stathandle;
	OmsT_Convergence_Handle		convergence_handle;
	} IKE_Ptc_Shared_Data;


/* Contains all the information that will be provided in the ICI	*/
/* that must be sent to IKE when initiating an exchange.			*/
typedef struct IKE_Ici_Exchange_Data
	{
	IKE_Version					requested_version;
	IKE_Client_Protocol			client_protocol;
	int							spi_to_delete;
	void*						client_data_ptr;
	} IKE_Ici_Exchange_Data;




/**************************************/
/***** PUBLIC FUNCTION PROTOTYPES *****/
/**************************************/

/*** MUST BE CALLED BEFORE USING PACKAGE (DONE AT BEGGING OF SIMULATION BY IKE_DISPATCH) ***/

void
IKE_Package_Init (void);


/*** THESE FUNCTIONS REPRESENT THE IKE API TO BE USED BY EXTERNAL MODULES ***/

void
IKE_Exchange_Register (Objid ike_objid,
					   IKE_Client_Protocol client_protocol,
					   void* client_data_ptr);


void
IKE_Initiate_Exchange (Objid ike_objid,
					   IKE_Version version,
					   IKE_Client_Protocol client_protocol,
					   void* client_data_ptr);

void
IKE_Initiate_Orphan_SA_Recovery (Objid ike_objid,
								 IKE_Version version,
								 IKE_Client_Protocol client_protocol,
								 int spi_to_delete,
								 void* client_data_ptr);



/***** IKE API SUPPORT FUNCTIONS *****/
IKE_Ptc_Shared_Data*
ike_shared_data_create (IKE_Module_Data* module_data_ptr,
						unsigned int exchange_id,
						IKE_Client_Protocol client_protocol,
						int spi_to_delete,
						void* client_data_ptr);

void
ike_shared_data_destroy (IKE_Ptc_Shared_Data* ptc_shared_data_ptr);

IKE_Ici_Exchange_Data*
ike_ici_exchange_data_create (IKE_Version version,
							  IKE_Client_Protocol protocol,
							  int spi_to_delete,
							  void* client_data_ptr);

void
ike_ici_exchange_data_destroy (IKE_Ici_Exchange_Data* ici_exchange_data_ptr);

void
ike_update_traffic_sent_stats (IKE_Ptc_Shared_Data* ptc_shared_data_ptr,
							   Packet* ike_pkptr);

void
ike_update_traffic_rcvd_stats (IKE_Ptc_Shared_Data* ptc_shared_data_ptr,
							   Packet* ike_pkptr);


/***** ODB and DES Log Message Functions *****/
void
ike_error_write (Boolean create_odb_message,
				 const char* symptom_message,
				 const char* result_message,
				 const char* cause_message);

void
ike_warning_write (Boolean create_odb_message,
				   const char* symptom_message,
				   const char* result_message,
				   const char* cause_message);

void
ike_log_no_transport_mode_transforms (void);




EXTERN_C_END




#endif /* HDR_IKE_H */
