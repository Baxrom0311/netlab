/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_vrf_table.h (5485 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/****************************************/
/*      Copyright (c) 1987-2008	*/
/*	by OPNET Technologies, Inc.	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Header File to hold structures	**/
/** for VRF tables 			**/
#ifndef			_IP_VRF_TABLE_H_INCL_
#define			_IP_VRF_TABLE_H_INCL_

/** Include directives.			**/
#include	<opnet.h>
#include	<ip_addr_v4.h>
#include	<ip_rte_v4.h>
#include 	<ip_cmn_rte_table.h>
#include 	<ip_rte_map_support.h>
#include	<bgp.h>

#if defined (__cplusplus)
extern "C" {
#endif

typedef enum
	{
	IpC_Rte_Target_Import,
	IpC_Rte_Target_Export,
	IpC_Rte_Target_Import_Export
	} IpT_Rte_Target_Type;

/* Route Distinguisher as defined in RFC2547bis	*/
/* Used for BGP/MPLS VPNs						*/
typedef struct IpT_Route_Distinguisher
	{
	short	type;

	union
		{
		IpT_Address	ip_address;
		int		as_number;
		} admin_field;
	int			assigned_number;
	
	} IpT_Route_Distinguisher;


/** The VRF table data type.		 **/
typedef struct IpT_Vrf_Table
	{
	IpT_Cmn_Rte_Table*			ip_cmn_rte_table_ptr;
	IpT_Route_Distinguisher*	route_distinguisher;
	MplsT_Label*				vrf_label;
	BgpT_Community_List*		export_rt_comm_lptr;
	BgpT_Community_List*		import_rt_comm_lptr;
	IpT_Rte_Map_Entry*			export_policy_ptr;
	IpT_Rte_Map_Entry*			import_policy_ptr;	
	char*						vrf_name;
	int							tbl_index;	/* Index of this table in the VRF table array in IP module data VRF info.	*/
	} IpT_Vrf_Table;

typedef struct IpT_Vrf_Info
	{
	struct IpT_Vrf_Table** 	vrf_table_array;
	struct IpT_Vrf_Table**	intf_index_to_vrf_table_array;
	int						num_vrfs;
	} IpT_Vrf_Info;


/* Default VRF index, if an interface does not belong to a VRF.	*/
#define		IPC_VRF_INDEX_NONE		-1
#define 	IPC_VRF_LABEL_INVALID	-1

/** ------ Function Declarations ------	**/

IpT_Vrf_Table*		ip_vrf_table_create (Objid node_objid, char* vrf_name, IpT_Rte_Module_Data* iprmd_ptr);

Compcode			ip_vrf_table_entry_delete (IpT_Vrf_Table* route_table, IpT_Address dest, IpT_Address mask, 
								IpT_Address next_hop, IpT_Rte_Proc_Id proto);

Boolean				ip_vrf_table_entry_exists (IpT_Vrf_Table* route_table, IpT_Address dest, IpT_Address mask, int admin_distance);

void				ip_vrf_table_entry_update (IpT_Rte_Module_Data* iprmd_ptr, IpT_Address next_bgp_hop_addr, MplsT_NHLFE* top_nhlfe_ptr, int new_metric);

int					ip_vrf_table_rd_compare (IpT_Route_Distinguisher* first_route_distinguisher, IpT_Route_Distinguisher* second_route_distinguisher);

Compcode 			ip_vrf_table_lookup (IpT_Vrf_Table* vrf_table, IpT_Address dest_addr, MplsT_Label* top_label_ptr, MplsT_Label* bottom_label_ptr, 
								int* out_intf_index, IpT_Address* next_hop_addr, MplsT_NHLFE** top_nhlfe_pptr, MplsT_NHLFE** bottom_nhlfe_pptr);
								
void				ip_vrf_port_info_mpls_switching_info_get (IpT_Port_Info* port_info_ptr, int* intf_index_ptr, IpT_Address* next_hop_ptr,
								MplsT_Label* top_label_ptr, MplsT_Label* bottom_label_ptr, MplsT_NHLFE** top_nhlfe_pptr, MplsT_NHLFE** bottom_nhlfe_pptr,
								IpT_Rte_Module_Data* iprmd_ptr);

IpT_Vrf_Table* 		ip_vrf_table_from_list (List* vrf_table_lptr, const char* vrf_name);

IpT_Vrf_Table*		ip_vrf_table_get (const char* vrf_name, IpT_Rte_Module_Data* iprmd_ptr);

IpT_Port_Info		ip_vrf_entry_port_info_create (IpT_Address next_hop, MplsT_NHLFE* top_nhlfe_ptr,	
								MplsT_Label* bottom_label_ptr, int outgoing_intf, IpT_Rte_Module_Data* iprmd_ptr); 

int					ip_vrf_index_for_intf_index_get (IpT_Rte_Module_Data* iprmd_ptr, int intf_index);

IpT_Vrf_Table*		ip_vrf_table_from_label_get (IpT_Rte_Module_Data* iprmd_ptr, MplsT_Label label);

#define				ip_node_is_pe(_iprmd_ptr) ((_iprmd_ptr)->vrf_info_ptr!=OPC_NIL)

/* Note: Some of the following macros assume that vrf_info_ptr is not NIL.	*/
/* Such functions should be called only if ip_node_is_pe () is TRUE.		*/

/* Check for invalid value for intf index (INVALID, NULL0) etc.	*/
#define				ip_vrf_table_for_intf_index_get(_iprmd_ptr, i) ((i<0) ? OPC_NIL : ((_iprmd_ptr)->vrf_info_ptr->intf_index_to_vrf_table_array[i]))

#define				ip_vrf_table_num_vrfs_get(_iprmd_ptr) (((_iprmd_ptr)->vrf_info_ptr != OPC_NIL)? ((_iprmd_ptr)->vrf_info_ptr->num_vrfs) : 0)
#define				ip_vrf_table_for_vrf_index_get(_iprmd_ptr, i) ((_iprmd_ptr)->vrf_info_ptr->vrf_table_array [i])
#define				ip_vrf_table_name_get(_ip_vrf_table) ((_ip_vrf_table != OPC_NIL)? ((_ip_vrf_table)->vrf_name) : OPC_NIL)
#define				ip_vrf_table_vrf_label_get(_ip_vrf_table) ((((_ip_vrf_table) != OPC_NIL) && ((_ip_vrf_table)->vrf_label != OPC_NIL))? (*((_ip_vrf_table)->vrf_label)) : IPC_VRF_LABEL_INVALID)
#define				ip_vrf_table_cmn_rte_table_get(_vrf_table) ((_vrf_table != OPC_NIL)? ((_vrf_table)->ip_cmn_rte_table_ptr) : OPC_NIL)
#define				ip_vrf_table_vrf_index_get(_vrf_table) ((_vrf_table)->tbl_index)

BgpT_Community_List*	ip_vrf_bgp_comm_list_from_list_create (List* comm_number_lptr);
void					ip_vrf_rd_print (char* rd_str, IpT_Route_Distinguisher* rd_ptr);
void 					ip_vrf_info_print (IpT_Vrf_Table* vrf_table_ptr);

#define 			ip_vrf_table_policies_exist(_vrf_table) ((OPC_NIL != (_vrf_table)->export_rt_comm_lptr) || (OPC_NIL != (_vrf_table)->import_rt_comm_lptr) || \
																(OPC_NIL != (_vrf_table)->export_policy_ptr) || (OPC_NIL != (_vrf_table)->import_policy_ptr))

#if defined (__cplusplus)
} /* end of 'extern "C" {' 		*/
#endif

#endif	/* _IP_VRF_TABLE_H_INCL_	*/

