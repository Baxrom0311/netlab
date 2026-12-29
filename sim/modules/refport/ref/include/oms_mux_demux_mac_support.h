/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_mux_demux_mac_support.h (1831 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of oms_mux_demux_mac_interface, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** access_Service_net.h: Header file 		**/
/** for the Access Service Network model.	**/

/****************************************/
/*      Copyright (c) 1986-2008     	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_MUX_DEMUX_MAC_SUPPORT_H_INCL_
#define _OMS_MUX_DEMUX_MAC_SUPPORT_H_INCL_

#include <opnet.h>
#include <prg_bin_hash.h>
#include <ip_rte_support.h>
#include <oms_tan.h>
#include <ip_support.h>
#include <oms_pr.h>


EXTERN_C_BEGIN
	
#define OMSC_UPDATE_MUX_DEMUX_CODE	2727
#define OMSC_REMOVE_MUX_DEMUX_CODE	2728

#define oms_mux_demux_user_info_deallocate(_user_info_ptr) (op_prg_mem_free(_user_info_ptr))
#define oms_mux_demux_user_info_allocate() ((OmsT_Mux_Demux_User_Info*)op_prg_mem_alloc(sizeof (OmsT_Mux_Demux_User_Info)))
#define oms_mux_demux_available(_mux_demux_objid) (op_id_check (_mux_demux_objid) == OPC_TRUE)

	
typedef struct OmsT_Mux_Demux_User_Info
	{
	int 			sector_out_stream_index;
	InetT_Address* 	user_ip_addr_ptr;
	OpT_Int64		user_mac_addr;
	Boolean			deallocate_memory;
	} OmsT_Mux_Demux_User_Info;

Objid	oms_mux_demux_mac_interface_module_discover (Objid mac_objid);
void	oms_mux_demux_user_position_update (Objid mux_demux_objid, int to_mac_stream_index, InetT_Address* user_ip_inet_addr_ptr, OpT_Int64 user_mac_addr,  OmsT_Mux_Demux_User_Info* caller_mux_demux_state_info_ptr);
void	oms_mux_demux_user_position_remove (Objid mux_demux_objid, int to_mac_stream_index, InetT_Address* user_ip_inet_addr_ptr, OpT_Int64 user_mac_addr,  OmsT_Mux_Demux_User_Info* caller_mux_demux_state_info_ptr);


EXTERN_C_END
	
#endif /* #ifndef _ACCESS_sERVICE_NET_H_INCL_	*/
