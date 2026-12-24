/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_observer.h (2377 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of manet/manet_rte_mgr.pr.c, rrp/hsrp.pr.c, rrp/hsrp_group.pr.c and rrp/rrp_mgr.pr.c.
 */
/****************************************/
/* 	     Copyright (c) 1987-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef HDR_IP_OBSERVER_H
#define HDR_IP_OBSERVER_H

#include <opnet.h>

EXTERN_C_BEGIN

/* Used by observer-client during registration */
#define IPC_INTRPT_TYPE_FAILREC_ALL				1
#define IPC_INTRPT_TYPE_FAILREC_ALL_LINK		2
#define IPC_INTRPT_TYPE_FAILREC_ALL_NODE		3
#define	IPC_INTRPT_TYPE_FAILREC_ALL_LOCAL_LINKS 4
#define IPC_INTRPT_TYPE_FAILREC_SPECIFIC_LINK   5
#define IPC_INTRPT_TYPE_FAILREC_SPECIFIC_NODE	6
#define IPC_INTRPT_TYPE_DYN_ASSIGNMENT_NODE		7
#define IPC_INTRPT_TYPE_DYN_ASSIGNMENT_IFACE	8
	
/* Given to observer-client as feedback */
#define IPC_OBSERVER_INTRPT_LIMIT 		-9000
#define IPC_OBSERVER_INTRPT_LOWER_LIMIT	-9010
#define IPC_INTRPT_TYPE_LINK_FAIL 		-9001
#define IPC_INTRPT_TYPE_LINK_RECOVER 	-9002
#define IPC_INTRPT_TYPE_NODE_FAIL		-9003
#define IPC_INTRPT_TYPE_NODE_RECOVER	-9004

/* String prefixes for Dynamic assignment registy entries */
#define IPC_OBSERVER_DYN_NODE_STR		"DN"
#define	IPC_OBSERVER_DYN_IFACE_STR		"DI"
	
typedef struct 
	{
	Prohandle 	client_phandle;		/* Client process handle 					*/
	Objid		client_mod_id;		/* Client Module ID							*/
	void*		client_sptr;		/* State-Info stored by client during regn	*/	
	int			interface_index;	/* Interface-index if it is link failure  	*/	
									/* given to client as feedback.				*/
	int			member_intf_index;	/* Member interface index if the interface	*/
									/* is part of a group.						*/
	Objid       fail_rec_objid;     /* Objid of the failed/recovered link/node  */ 
	} IpT_Observer_Client_Info;


/* Externally Callabale Procedure Prototypes */
PrgT_String_Hash_Table* ip_observer_registry_obtain (void);

void ip_observer_client_register (Objid client_node_objid, int intrpt_type, char* iface_name, 
	char* node_name, Prohandle client_prohandle, Objid client_mod_id, void* client_state_ptr);

void ip_observer_client_deregister (Objid client_node_objid, int intrpt_type, char* iface_name, 
	char* node_name, Prohandle client_prohandle, Objid client_mod_id);

List* ip_observer_client_info_get (const char* hash_key);


EXTERN_C_END
#endif /* HDR_IP_OBSERVER_H */
