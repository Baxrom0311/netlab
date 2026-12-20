/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_sup_lib.h (3950 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** gna_sup_lib.h                **/

/**	This file contains data type, macro	  **/
/**	and function definitions for utility  **/
/** functions provided by the GNA Support **/ 
/**	Package.		 					  **/

/****************************************/
/*       Copyright (c)  2001-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef	_GNA_SUP_LIB_H_INCLUDED_
#define _GNA_SUP_LIB_H_INCLUDED_


/***** Include Files *****/
#include	<stdio.h>
#include	<string.h>

#include	<opnet.h>

#include	<oms_pr.h>
#include	<oms_qm.h>
 
#if defined (__cplusplus)
extern "C" {
#endif


/*----- Macro Definitions  -----------------*/
#define GNA_MACRO_BIT_GET(x,p)		((x>>p)&1)
#define GNA_MACRO_BIT_SET(x,p)		((1<<p)|x)
#define GNA_MACRO_BIT_UNSET(x,p)	(x&(~(1<<p)))

/*----- Enumerated Constants ----------------*/
typedef enum
	{
    GnaC_Sup_Protocol_TCP,
    GnaC_Sup_Protocol_UDP,
    GnaC_Sup_Protocol_DDP,
    GnaC_Sup_Protocol_FC,
    GnaC_Sup_Protocol_X25,
    GnaC_Sup_Protocol_AAL2,
    GnaC_Sup_Protocol_AAL5,
    GnaC_Sup_Protocol_Unspecified
	} GnaT_Sup_Protocol;

/*----- Data Structure Definitions  -----------------*/
/* GnaT_Sup_Stat_Data: Used for supporting operations on statistics */
typedef struct
	{
	double sample_sum;
	double sample_sq_sum;
	double sample_count;
	} GnaT_Sup_Stat_Data;



/*-----SECTION-ECP (Externally Callable Procedures) -----------------*/
Objid				gna_sup_node_id_from_tpal_addr_get (const char* tpal_addr);
Compcode			gna_sup_tpal_addr_from_node_id_get (Objid node_objid, char* tpal_addr_buffer);

/*** Node Suport Functions ***/
Objid				gna_sup_tpal_module_id_get (Objid node_objid);
Objid				gna_sup_tcp_module_id_get (Objid node_objid);
Objid				gna_sup_udp_module_id_get (Objid node_objid);
Objid				gna_sup_fc_module_id_get (Objid node_objid);
Objid				gna_sup_x25_module_id_get (Objid node_objid);
Objid				gna_sup_atm_cc_module_id_get (Objid node_objid);
Objid				gna_sup_atm_call_control_module_id_get (Objid node_objid);
Objid				gna_sup_atm_tpal_intf_module_id_get (Objid node_objid);
Objid               gna_sup_app_module_id_get (Objid node_objid);
Objid        		gna_sup_module_id_get_core (Objid node_objid, const char* attr_name, const char* attr_value);

/*** Conversion Support Functions ***/
OmsT_Qm_Tos			gna_sup_tos_enum_get (int tos_int);
GnaT_Sup_Protocol	gna_sup_protocol_str_to_enum (const char* protocol_str);
void				gna_sup_protocol_enum_to_str (GnaT_Sup_Protocol protocol_enum, char* protocol_str_buf);

/** Lists Suport Functions **/
void			gna_sup_lists_merge (List* merge_to_lptr, List* merge_from_lptr);

/*** Memory Suport Functions ***/
void*			gna_sup_pmo_alloc (const char* mem_tag, int mem_size, int increment);
void*			gna_sup_cmo_alloc (const char* mem_tag, int mem_size);

/*** Simulation Attribute Support FUnctions ***/
char*			gna_sup_net_name_sim_attr_get (void);
Boolean			gna_sup_api_safe_mode_enabled (void);

/*** Statistics Support Functions ***/
GnaT_Sup_Stat_Data*		gna_sup_stat_data_create (void);
void					gna_sup_stat_data_free (GnaT_Sup_Stat_Data* stat_data_ptr);
void					gna_sup_stat_sample_add (GnaT_Sup_Stat_Data* stat_data_ptr, double sample);
double					gna_sup_stat_mean_obtain (GnaT_Sup_Stat_Data* stat_data_ptr);
double					gna_sup_stat_variance_obtain (GnaT_Sup_Stat_Data* stat_data_ptr);

/*** Topology Support ***/
Boolean					gna_sup_net_topo_is_flat (void);

/*** Distribution Suport Functions ***/
OmsT_Dist_Handle		gna_sup_dist_load_from_string (const char* dist_string);


/*** Registry Functions - For Internal GNA Use Only ***/
void								gna_sup_tpal_addr_map_register (const char* tpal_addr, Objid node_objid);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* _GNA_SUP_LIB_H_INCLUDED_ */

