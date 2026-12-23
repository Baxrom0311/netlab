/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_custom_attr_support.h (5549 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of sna_host, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** gna_custom_attr_support.h    **/

/**	This file contains Constants, Macros  **/
/**	and function definitions used by      **/
/** GNA Custom Application Model.	      **/

/****************************************/
/*       Copyright (c)  2001-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef	_GNA_CUSTOM_ATTR_SUPPORT_H_INCLUDED_
#define _GNA_CUSTOM_ATTR_SUPPORT_H_INCLUDED_


/***** Include Files *****/
#include	<opnet.h>
#include	<gna_sup_lib.h>
#include	<gna_custom_app_notif_log_support.h>
 
#if defined (__cplusplus)
extern "C" {
#endif


/*----- Macro Definitions  -----------------*/
#define		GNAC_CA_ACE_PARAMS_ATTR_STR_LEN_MAX		2096

/*----- Constants -----*/

/*----- Enumerated Constants ------*/


/*----- Data Structure Definitions  -----------------*/

/*** Structures for Parsing Attributes ***/

/** Phase Attributes **/

/* GnaT_CA_Attr_Src_to_Dest_Traffic: Mirrors the Source->Dest Traffic Attribute */
typedef struct
	{
	char*	init_time_sec;
	char*	req_count;
	char*	inter_req_time_sec;
	char*	req_pk_size_bytes;
	char*	pk_per_req;
	char*	inter_pk_time_sec;
	char*	server_job_name;
	} GnaT_CA_Attr_Src_to_Dest_Traffic;

/* GnaT_CA_Dest_to_Src_Traffic: Mirrors the Dest->Source Traffic Attribute */
typedef struct
	{
	char*	req_proc_time_sec;
	char*	resp_pk_size_bytes;
	char*	pk_per_resp;
	char*	inter_pk_time_sec;
	char*	server_job_name;
	} GnaT_CA_Attr_Dest_to_Src_Traffic;

/* GnaT_CA_Attr_Phase_Timeout: Mirrors the Timeout Properties Attribute */
typedef struct
	{
	double	max_phase_duration;
	int		timeout_action;
	} GnaT_CA_Attr_Phase_Timeout;

/* GnaT_CA_Attr_Connection_Desc: Mirrors the Connection Attribute */
typedef struct
	{
	char*	tag;
	int		protocol;
	int		port;
	int		policy;
	} GnaT_CA_Attr_Connection_Spec;

/* GnaT_CA_Attr_Connection: Mirrors the Transport Connection Attribute */
typedef struct
	{
	int		policy;
	List*	conn_spec_attr_lptr;
	} GnaT_CA_Attr_Connection;

/* GnaT_CA_Attr_Phase_Desc: Mirrors the Phase specifications in each row */
/* of a manually configured task										 */
typedef struct
	{
	char*									phase_name;
	char*									start_point;
	char*									symbolic_source;
	char*									symbolic_dest;
	GnaT_CA_Attr_Src_to_Dest_Traffic*		src_to_dest_traffic_attr_ptr;
	GnaT_CA_Attr_Dest_to_Src_Traffic*		dest_to_src_traffic_attr_ptr;
	int										req_resp_pattern;
	int										end_of_phase_marker;
	GnaT_CA_Attr_Phase_Timeout*				timeout_attr_ptr;
	GnaT_CA_Attr_Connection*				connection_attr_ptr;
	} GnaT_CA_Attr_Phase_Desc;

/* GnaT_CA_Attr_Task_Spec: Mirrors the Task Specifications Attribute */
typedef struct
	{
	char*		task_name;
	List*		phase_desc_attr_lptr;
	int			conn_policy;
	char*		ace_filename;
	char*		ace_params_attr_str;
	} GnaT_CA_Attr_Task_Spec;

/** Application Attributes **/

/* GnaT_CA_Attr_Task_Desc: Mirrors the Task Description Attribute */
typedef struct
	{
	char*	task_name;
	int		task_weight;	
	} GnaT_CA_Attr_Task_Desc;

/* GnaT_CA_Attr_Task_Ordering: Mirrors the Task Ordering Attribute */
typedef struct
	{
	int		task_ordering;
	int		num_used_tasks;	
	} GnaT_CA_Attr_Task_Ordering;


/* GnaT_CA_Attr_RSVP_Params: Mirrors the RSVP Parameters Attribute */
typedef struct
	{
	Boolean		rsvp_status;
	char*		outbound_flow;
	char*		inbound_flow;	
	} GnaT_CA_Attr_RSVP_Params;


/* GnaT_CA_Attr_Desc: Mirrors the Custom Application Attribure */
typedef	struct
	{
	List*					  	task_desc_attr_lptr;
	GnaT_CA_Attr_Task_Ordering*	task_ordering_attr_ptr;
	char*						default_transport_protocol;
	int							default_transport_port;
	int							default_type_of_service;
	int							conn_policy;
	GnaT_CA_Attr_RSVP_Params*	rsvp_params_attr_ptr;
	int							ACE_task_interdependency;
	}GnaT_CA_Attr_Desc;


/*-----SECTION-ECP (Externally Callable Procedures) -----------------*/

/* Custom Application Attribute Parsers */
GnaT_CA_Attr_Desc*			gna_ca_attr_parse (Objid ca_attr_objid);

/* Task Attribute Parsers */
GnaT_CA_Attr_Task_Spec*		gna_ca_task_attr_parse (Objid task_attr_objid);

/*** Memory Functions ***/
void	gna_ca_attr_free (GnaT_CA_Attr_Desc* ca_attr_desc_ptr);
void	gna_ca_task_attr_free (GnaT_CA_Attr_Task_Spec* task_spec_attr_ptr);

/*** Debugging Support Functions ***/

/*** Application Attributes Printing Functions ***/
void	gna_ca_attr_print 				(GnaT_CA_Attr_Desc* ca_attr_desc_ptr);
void	gna_ca_task_desc_attrs_print 	(List* task_desc_attr_lptr);
void	gna_ca_task_desc_attr_print 	(GnaT_CA_Attr_Task_Desc* task_desc_attr_ptr);
void   	gna_ca_task_ordering_attr_print (GnaT_CA_Attr_Task_Ordering* task_ordering_attr_ptr);
void   	gna_ca_rsvp_params_attr_print 	(GnaT_CA_Attr_RSVP_Params* rsvp_params_attr_ptr);

/*** Task Attributes Printing Functions ***/
void	gna_task_spec_attr_print 			(GnaT_CA_Attr_Task_Spec* task_spec_attr_ptr);
void	gna_phase_spec_attr_print 			(GnaT_CA_Attr_Phase_Desc* phase_desc_attr_ptr);
void	gna_phase_src_to_dest_traffic_print (GnaT_CA_Attr_Src_to_Dest_Traffic* src_to_dest_traffic_attr_ptr);
void	gna_phase_dest_to_src_traffic_print (GnaT_CA_Attr_Dest_to_Src_Traffic* dest_to_src_traffic_attr_ptr);
void	gna_phase_timeout_print 			(GnaT_CA_Attr_Phase_Timeout* timeout_attr_ptr);
void	gna_phase_connection_print 			(GnaT_CA_Attr_Connection* connection_attr_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* _GNA_CUSTOM_ATTR_SUPPORT_H_INCLUDED_ */
