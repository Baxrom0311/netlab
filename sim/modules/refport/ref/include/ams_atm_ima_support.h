/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_atm_ima_support.h (1323 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* ams_atm_ima_support.h */
/* Header file for ams_atm_ima_support.ex.c file */


/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


/* Protect against multiple includes. 	*/
#ifndef	_AMS_ATM_IMA_SUP_H_INCLUDED_
#define _AMS_ATM_IMA_SUP_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/* Function prototypes. */
void		ams_atm_ima_ports_grp_configure (AtmT_Port_Data*, Objid);
Boolean		ams_atm_ima_member_port (AtmT_Port_Desc*, Objid);
int			ams_atm_ima_outstrm_get (AtmT_Port_Desc*, int*);
Compcode 	ams_atm_ima_check_link_failure (AtmT_Port_Desc*, Objid, Boolean*);
Compcode 	ams_atm_ima_check_link_recovery (AtmT_Port_Desc*, Objid, Boolean*);
int			ams_atm_ima_num_active_ports_get (AtmT_Ima_Data* ima_desc_ptr); 
void		ams_atm_ima_flow_id_swap (OmsT_Bgutil_Tracer_Packet_Info* trc_pkt_info_ptr, 
				AtmT_Ima_Data* ima_desc_ptr, int phy_port_index); 


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _AMS_ATM_IMA_SUP_H_INCLUDED_ */
