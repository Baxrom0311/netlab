/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/sna_support.h (2554 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of sna_host, sna_sess_cntl, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** sna_support.h									**/
/** SNA Model suite support package definitions.	**/
 
/****************************************/
/*  Copyright (c) 1987-2008           */
/*    by OPNET Technologies, Inc.       */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _HDR_SNA_SUPPORT_H_
#define _HDR_SNA_SUPPORT_H_

#include		"ip_addr_v4.h"
#include		"oms_dt.h"

#if defined (__cplusplus)
extern "C" {
#endif

typedef enum SnaT_Ru_Cmd
	{
	SnaC_Cmd_Undef,
	SnaC_Cmd_Sess_Open,
	SnaC_Cmd_Bind,
	SnaC_Cmd_Bind_Ack,
	SnaC_Cmd_Sdt,
	SnaC_Cmd_Data,
	SnaC_Cmd_Unbind,
	SnaC_Cmd_Unavail
	} SnaT_Ru_Cmd;

typedef enum SnaT_Ru_Type
	{
	SnaC_Ru_Req = 0,
	SnaC_Ru_Resp = 1
	} SnaT_Ru_Type;

typedef enum SnaT_Sess_Status
	{
	SnaC_Sess_Status_Undef,
	SnaC_Sess_Status_Active
	} SnaT_Sess_Status;


typedef enum SnaT_Node_Type
	{
	SnaC_Host = 5,
	SnaC_Fep = 4,
	SnaC_CC = 2,
	SnaC_terminal = 1
	} SnaT_Node_Type;

/* Enumerated constants for different GNA application types.	*/
typedef enum SnaT_Application_Name
	{
	SnaC_App_File_Transfer,
	SnaC_App_Terminal
	} SnaT_Application_Name;

typedef struct
    {
    List*		address_list;
    int			next_address;
    int			highest_address;
    int			lowest_address;	  
    } SnaT_Subarea_Address_List;

typedef struct	
	{
	int			host_sess_id;
	int			cip_sess_id;
	OmsT_Dt_Key	local_key;
	OmsT_Dt_Key	remote_key;
	int			subarea_addr;
	int			element_addr;
	int			send_pacing_window_size;
	int			send_pacing_count;
	int			receive_pacing_window_size;
	int			receive_pacing_count;
	List*		pkt_queue_lptr;
	int			pkt_queue_size;
	Boolean		pacing_resp_reqd;
	} SnaT_Lu_Session_Record;


typedef struct
	{
	int				cip_session_id;
	int				host_session_id;
	OmsT_Dt_Key		local_key;
	OmsT_Dt_Key		remote_key;
	int				subarea_addr;
	int				element_addr;
	SnaT_Ru_Cmd		command;
	} SnaT_Ru_Pkt_Fields;

typedef struct
	{
	int			session_id;
	IpT_Address	ip_addr;
	int			port;
	int			subarea_address;
	int			element_address;
	} SnaT_Pkt_Fields;


SnaT_Ru_Pkt_Fields*		sna_pkt_fdstruct_create (void);
SnaT_Ru_Pkt_Fields*		sna_pkt_fdstruct_copy (SnaT_Ru_Pkt_Fields* pk_fd_ptr);
void					sna_pkt_fdstruct_destroy (SnaT_Ru_Pkt_Fields* pk_fdstruct_ptr);
void					sna_pkt_fdstruct_print (SnaT_Ru_Pkt_Fields* pk_fdstruct_ptr);
void					sna_pkt_fields_pkprint (void* arg_field_ptr, Prg_List* output_list);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif 
