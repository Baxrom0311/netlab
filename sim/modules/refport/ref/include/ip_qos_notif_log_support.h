/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_qos_notif_log_support.h (2694 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** ip_qos_notif_log_support.h				**/
/** IP QOS support package					**/
/** for simulation notification logging.	**/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IP_QOS_NOTIF_LOG_SUPPORT_H_INCL_
#define	_IP_QOS_NOTIF_LOG_SUPPORT_H_INCL_

/**  Data Types       **/
typedef enum
    {
	IpC_QoS_Log_Conflict_QoS_Scheme        =  0,
	IpC_QoS_Log_Conflict_Scheduling        =  1,
	IpC_QoS_Log_Unsupport_In_Iface_Scheme  =  2,
    IpC_QoS_Log_Unsupport_Flow_Based       =  3,
	IpC_QoS_Log_Invalid_Profile            =  4
    } IpT_QoS_Log_Problem_Type;


typedef enum
    {
	IpC_QoS_Log_Unresolved_Entry_Name      =  0,
	IpC_QoS_Log_Unresolved_Iface_Name      =  1,
	IpC_QoS_Log_Unresolved_Iface_Match     =  2,
	IpC_QoS_Log_Unresolved_ACL_Name        =  3
    } IpT_QoS_Log_Unresolved_Info;


	
#if defined (__cplusplus)
extern "C" {
#endif

/** Funtion Declarations.		**/
void			ip_qos_notif_log_handles_init (void);
void			wfqnl_protwarn_pkdropped (SimT_Pk_Id pkid, SimT_Pk_Id pktreeid);
void			wfqnl_protwarn_missing_port (SimT_Pk_Id pkid, SimT_Pk_Id pktreeid);
void			wfqnl_configwarn_use_bg_traffic (void);
void			carnl_protwarn_pk_fragmented (SimT_Pk_Id pkid, SimT_Pk_Id pktreeid);
void			carnl_configwarn_missing_profile (char* missing_profile);
void			rednl_confwarn_threshold_misconfiguration (char* profile_name);
void 			rednl_no_support_for_bgutil (void);
void			qosnl_confwarn_missing_conf_obj ();
void			qosnl_confwarn_stat_dim_exceed (double time, int dimension);
void            qosnl_proc_rate_unspecified (const char* intf_name, double rate);
void			rsvpnl_no_intf_support (void);
void            qosnl_missing_profile (char* missing_profile);
void            qosnl_no_queues_configured (Objid module_id, char * profile_name);

void            qosnl_invalid_unsupported_qos_info (IpT_QoS_Log_Problem_Type problem_type, 
					Objid module_id, char * interface_name, char * policy_name, char * profile_name, 
					char * scheme_type);

void            qosnl_qos_info_not_resolved (IpT_QoS_Log_Unresolved_Info unresolved_info, 
					Objid module_id, char * entry_name, char * attribute_name);

void			ip_qosnl_rsvp_config_check_write (void* PRG_ARG_UNUSED (state_ptr), int PRG_ARG_UNUSED (code));
void			ip_qosnl_rsvp_config_missing_msg_add (char* intf_name, Objid node_objid);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _IP_QOS_NOTIF_LOG_SUPPORT_H_INCL_ */
