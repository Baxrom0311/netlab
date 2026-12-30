/* PROVENANCE: the reference's own process model umts/umts_sgsn.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m umts_sgsn -mod_dirs C:\Users\Docker\nlgen_pr
 * (230978 bytes, 5158 lines as generated; sha256 c7e7ce9fae7e15c0a7f49436b5b0a1015b07e9139bf6d0f12049bd687a65b73d).
 * The installation ships this model as a .pr.m only. Manifest row: model `umts_sgsn` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: umts_sgsn.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char umts_sgsn_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA52 6B2AFA52 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include	<math.h>
#include	"umts_defs.h"
#include	"oms_auto_addr_support.h"
#include	"oms_pr.h"
#include	"oms_dist_support.h"
#include	"ip_addr_v4.h"
#include	"ip_dgram_sup.h"
#include	"ip_rte_v4.h"
#include	"ip_qos_support.h"
#include	"ip_auto_addr_sup_v4.h"
#include    "nato.h"
#include	"umts_gtp_support.h"
#include 	"ip_rte_support.h"
#include	"umts_support.h"
#include	"umts_logical_ch_support.h"

/***** Constants *****/

/* This small value is used when a timer expires	*/
/* to prevent double arithmetic precision errors.	*/
#define		UMTSC_PRECISION_RECOVERY	0.000000001

/* Stream indexes with surrounding modules.			*/
#define		TO_HIGHER_LAYER		0
#define		FROM_HIGHER_LAYER	0

/* Define the type of P-TMSI addresses use for nato	*/
/* package.											*/
#define		PTMSI_ADDR_TYPE		NATOC_LOWER_LAYER_ADDR_TYPE_0

/* Special value for internal UE index.				*/
#define		NOT_ATTACHED		-1

/* Interrupt codes.									*/
#define		INIT_CODE			0	
#define		NETWORK_DELAY_CODE	1

/* Masks that are applied to self interrupt codes	*/
/* to determine the timer and the internal ID of	*/
/* the attached UEs that are associated with the	*/
/* self interrupt. The first (most significant) 8	*/
/* bits of the code determines the type of the		*/
/* timer, the following 3 bits indicate the QoS		*/
/* associated with the interrupt, and the remaining	*/
/* 22 bits contain the ID of the UE. The codes with	*/
/* first 8 bits all zero are used for self			*/
/* interrupts that are not timer related.			*/
#define		TIMER_MASK		0xFF000000
#define		QOS_MASK		0x00E00000
#define		UE_ID_MASK		0x001FFFFF

/* Number of bits in interrupt codes reserved for	*/
/* UE ID. This is used in shift operations to get	*/
/* and set QoS information in the codes.			*/
#define		MASK_ID_BITS	21

/***** Enumerated Types *****/

/* Enumerated type for the timers used in this		*/
/* process model.									*/
typedef enum UmtsT_Cn_Timer_Codes
	{
	UmtsC_Cn_T3350      = 0x01000000,
	UmtsC_Cn_T3385		= 0x02000000,
	UmtsC_Cn_Trab_Assgt = 0x03000000,
	UmtsC_Cn_Hold_Timer = 0x04000000,
	UmtsC_Cn_T3386 		= 0x05000000,
	} UmtsT_Cn_Timer_Codes;


/***** Global Variables *****/

/* Home Locator Register database					*/
extern PrgT_String_Hash_Table	*hlr_dbase_hash_table;

/* Declare a global variable to store the total number of UEs in the entire network. This variable is	*/
/* originally declared in the ADM_CNTL process model of UTRAN node.										*/
extern int			global_ue_count;

/* A global SGSN flag that indicates whether the uniqueness of the the IDs of CN nodes are verified.	*/
/* The flag is used to assure that the verification test is execited only once.							*/
Boolean				cn_ids_verified = OPC_FALSE;

/***** Typedefs *****/

typedef struct UmtsT_Cn_Pdp_Profile
	{
	unsigned int			pdp_addr;
	int						pdp_type;  				/* IP, PPP, ...                                                   */
	UmtsT_Pdp_Status		pdp_state; 				/* ACTIVE, or INACTIVE                                            */
	UmtsT_Qos_Profile		qos; 	
	int						nsapi;
	Boolean					awaiting_tunnel;	
	Boolean					tunnel_ready;	
	int						rab_id;
	Boolean					awaiting_rab;			/* True if service acc sent to UE and awaiting RAB resp from RNC. */ 
	Boolean		   			rab_setup_f_attr; 		/* True if there is currently an established, active RAB.		  */
	UmtsT_Up_Mode_Value		up_mode;				/* user plane mode: transparent or support mode 25.415            */
	int						teid_iu;				/* Tunnel End Point Identifier for Iu: based on RAB_ID and IMSI   */
	int						teid_gngp;				/* Tunnel End Point Identifier for Gn, Gp: based on NSAPI & IMSI  */
	int						gtp_snd;				/* GTP-U sequence number of the next downlink N-PDU to send to UE */
	int						gtp_snu;				/* GTP-U sequence number of the next uplink N-PDU to send to GGSN */
	int						pdcp_snd;				/* sequence # of next downlink in-sequence PDCP-PDU to send to UE */
	int						pdcp_snu;				/* sequence # of next uplink in-seq PDCP-PDU expected from UE     */
	int						retry_count;			/* Monitor how many times signaling msgs (based on qos) are retx  */
	Evhandle				hold_time_evh;			/* Pkts buffered at SGSN are dropped after a maximum holding time */
	Evhandle				t3385_evh;				/* Handle for the interrupt that indicates the exp of T3385.	  */
	Packet*					req_pdp_act_pkptr;		/* Copy of GSM Request PDP Activation message for retrans.	 	  */
	Evhandle				trab_assgt_evh; 		/* Handle for the interrupt that indicates the exp of Trabassgt.  */
	Packet*					rab_assgt_req_pkptr; 	/* Copy of RANAP RAB Assignment Req packet for retrans.	 		  */
	Boolean					locked;
	Packet*					mod_pdp_req_pkptr;		/* Copy of GSM MODIFY PDP CONTEXT REQUEST message for retrans	  */
	Evhandle				t3386_evh; 				/* Handle for the interrupt that indicates the exp of T3386.	  */
	int						mod_pdp_retry_count; 	/* Monitor how many times MODIFY PDP CONTEXT REQUEST (based on 	  */
													/* qos) are retx.												  */
	UmtsT_Qos_Negotiation_Profile qos_neg;			/* QoS to be negotiated											  */
	Boolean					rab_renegotiated;		/* Flag the current RAB was renegotaited for at least once. 	  */
	double					mod_pdp_req_time;		/* Time when the SGSN requests to modify PDP context.			  */			
	} UmtsT_Cn_Pdp_Profile;


typedef struct UmtsT_Cn_Ue_Profile
	{
	int						imsi;
	int						attached_ue_id;			/* Internal ID of the attached UE.						 */
	int						strm_index;				/* Stream index of UTRAN serving to this UE.			 */					
	Boolean			   		attach_f;
	int						ms_status_f;			/* PMM-CONNECTED or PMM-IDLE 							 */
	int						retry_count;			/* Monitor how many times the attach req is retx.		 */
	Boolean					follow_on_req;
	Packet*					attach_accept_pkptr;	/* Copy of the attach accept pkt.						 */
	Evhandle				t3350_evh;				/* Handle to T3350 expiration event.					 */
	UmtsT_Cn_Pdp_Profile	pdp_profile [UMTSC_NUM_QOS_CLASSES];
	int						serving_rnc_id;
	IpT_Address				srnc_ip_addr;
	} UmtsT_Cn_Ue_Profile;

/***** Macros *****/

#define		ATTACH			(((type == OPC_INTRPT_STRM) && \
							  ((mt == UmtsC_Gmm_Attach_Request) || \
							   (mt == UmtsC_Gmm_Attach_Complete))) || \
							 ((type == OPC_INTRPT_SELF) && \
							  ((code & TIMER_MASK) == UmtsC_Cn_T3350)))

#define		DETACH			((type == OPC_INTRPT_STRM) && \
							(mt == UmstC_Gmm_Detach_Request))

#define		PDP_REQ			((type == OPC_INTRPT_STRM) && \
							 (mt == UmtsC_Gsm_Activate_PDP_Request))

#define		T3385_EXP		((type == OPC_INTRPT_SELF) && \
							 ((code & TIMER_MASK) == UmtsC_Cn_T3385))

#define		PDP_MODIFY		((type == OPC_INTRPT_STRM) && \
							((mt == UmtsC_Gsm_Modify_PDP_Accept_From_UE) || \
							 (mt == UmtsC_Gsm_Modify_PDP_Request_From_UE)))

#define		RAB_RESP		((type == OPC_INTRPT_STRM) && \
							 (mt == UmtsC_Ranap_RAB_Assignment_Response))

#define		TRAB_ASSGT_EXP	((type == OPC_INTRPT_SELF) && \
							 ((code & TIMER_MASK) == UmtsC_Cn_Trab_Assgt))

#define		RAB_REL			((type == OPC_INTRPT_STRM) && \
							(mt == UmtsC_Ranap_RAB_Release_Request))

#define		SERVICE			((type == OPC_INTRPT_STRM) && \
							(mt == UmtsC_Gmm_Service_Request))

#define		GTP_RES			((type == OPC_INTRPT_REMOTE) && \
							(mt == GTP_RESPONSE))

#define		PKT_ARVL		(((type == OPC_INTRPT_STRM && (mt == DATA || mt == VOICE_SETUP || mt == VOICE_CONNECT)) || \
							 (type == OPC_INTRPT_SELF && code == NETWORK_DELAY_CODE)) || (type == OPC_INTRPT_REMOTE && mt == GTP_REQUEST))

#define		PDP_C			(pdp_context_f == OPC_TRUE)

#define		RAB				(rab_setup_f == OPC_TRUE)

#define		CONN_M			(ms_status == CONNECTED)

#define		IDLE_M			(ms_status == IDLE)

#define		GTP_READY		(GTP_RES && CONN_M)

#define		RAB_MODIFY		((type == OPC_INTRPT_STRM) && \
							(mt == UmtsC_Ranap_RAB_Modification_Request))

#define		T3386_EXP		((type == OPC_INTRPT_SELF) && \
							 ((code & TIMER_MASK) == UmtsC_Cn_T3386))

/***** Function Prototypes *****/

static void					umts_cn_statistics_init (void);
static UmtsT_Cn_Ue_Profile*	umts_cn_ue_profile_create (void);
static void					umts_cn_ue_count_increment (unsigned int imsi);
static int					umts_cn_ue_id_get (int ptmsi);
static unsigned int			umts_cn_ptmsi_from_ip_addr_obtain (unsigned int dest_addr);
static void					umts_cn_rab_assgt_req_send (int ptmsi, int qos, double current_time, Boolean modify_rab);
static void					umts_cn_rab_assgt_req_release (int ptmsi, int qos, int rab_id, UmtsT_Ranap_Cause_Value cause, double current_time);
static void					umts_cn_rab_assgt_req_copy_destroy (UmtsT_Cn_Pdp_Profile* pdp_profile_ptr);
static void					umts_cn_req_pdp_act_send (int ptmsi, int qos, UmtsT_Cn_Ue_Profile* ue_profile_ptr, double current_time);
static void					umts_cn_act_pdp_accept_send (int ptmsi, int qos, UmtsT_Cn_Ue_Profile* ue_profile_ptr);
static void					umts_cn_act_pdp_reject_send (int ptmsi, int qos, UmtsT_Cn_Ue_Profile* ue_profile_ptr, double current_time, int attached_ue_id);
static void					umts_cn_network_packet_buffer (Packet* pkptr);
static void					umts_cn_rabassgt_response_out_of_time_log_write ();
static void					umts_cn_req_stat_record (UmtsT_Cn_Pdp_Profile *	pdp_profile_ptr, int qos, UmtsT_Rrc_Rab_Type rab_resp_type, UmtsT_Ranap_Cause_Value cause);
static void					umts_cn_ue_attached_list_dump (void);
static void					umts_cn_sim_end (const char* msg1, const char* msg2, const char* msg3);
static void					umts_sgsn_hlr_ue_registration (IpT_Address ue_ip_address, IpT_Address sgsn_iface_ip_address);
static void					umts_sgsn_gtp_tunnel_standby (IpT_Address ue_addr, int qos_type);
static void					umts_sgsn_gtp_tunnel_non_standby (IpT_Address ue_addr, int qos_type);
static void					umts_cn_set_cnid_in_connected_rncs (void);
static void 				umts_sgsn_hlr_table_print (PrgT_String_Hash_Table	*hlr_hash_table);
static void 				umts_sgsn_tos_to_qos_discovery (void);
static void 				umts_sgsn_gtp_discovery (void);
static void					umts_cn_req_pdp_act_pk_delete (UmtsT_Cn_Pdp_Profile* pdp_profile_ptr);
static void					umts_cn_pk_send_delayed (Packet *pkptr, UmtsT_Cn_Ue_Profile* ue_profile_ptr);
static void					umts_sgsn_gtp_command_send (int gtp_msg, IpT_Address ue_addr, int qos_type, IpT_Address end_point_address, int status, UmtsT_Comm_Direction comm_dir);
static IpT_Address			umts_sgsn_virtual_template_ip_addr_get (void);
static void 				umts_sgsn_gtp_command_process (unsigned int ue_addr, int qos_type);
static void					umts_cn_invalid_ip_and_non_ip_nodes_in_netwrok_log_write (void);
static void					umts_cn_pdp_mod_req_send (int ptmsi, int qos, UmtsT_Qos_Negotiation_Profile * qos_neg_profile_ptr, double current_time);
static void					umts_sgsn_mod_pdp_req_copy_destroy (UmtsT_Cn_Pdp_Profile* pdp_profile_ptr);
static void					umts_cn_modify_nonexisting_pdp_log_write (void);
static void					umts_cn_sig_msg_queue (Packet* pkptr, UmtsT_Cn_Ue_Profile* ue_profile_ptr, int qos);
static Packet*				umts_sgsn_packet_and_ici_copy (Packet* pkptr);

/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	int	                    		pkptr_arvl_f                                    ;	/* Flag that allows transition from the IDLE state to 	  */
	                        		                                                	/* the PAGING state when a packet is received at the CN	 */
	Boolean	                		pdp_context_f                                   ;	/* Flag that allows transition to PDP ACTIVATE state	   */
	                        		                                                	/* on receipt of a RAB ASSIGNMENT RESPONSE to activate	 */
	                        		                                                	/* the PDP CONTEXT (i.e. send a ACTIVATE PDP CONTEXT	   */
	                        		                                                	/* ACCEPT message to the UE).							                    */
	Boolean	                		rab_setup_f                                     ;	/* Flag that allows transition to the RAB SETUP state	 */
	                        		                                                	/* from the SERVICE REQUEST state to setup a new RAB	  */
	                        		                                                	/* on receipt of a SERVICE REQUEST.						              */
	Objid	                  		self_id                                         ;
	Objid	                  		node_id                                         ;
	Objid	                  		subnet_id                                       ;
	List*	                  		discovered_proc_records_lptr                    ;
	Objid	                  		ip_module_objid                                 ;
	Objid	                  		ip_strm_objid                                   ;
	OmsT_Pr_Handle	         		process_record_hdl                              ;
	int	                    		my_cn_id                                        ;	/* SGSN ID information used by IP auto addressing algorithm.	 */
	UmtsT_Cn_Ue_Profile**	  		ue_profile                                      ;	/* Contains the profiles of each UE at the CN.	 */
	int	                    		ms_status                                       ;	/* Keeps track of the current status of the UE:	 */
	                        		                                                	/* DETACHED, IDLE, or CONNECTED.				             */
	double	                 		t3350                                           ;	/* Timer started when sending the Attach Accept message to the UE */
	double	                 		t3385                                           ;	/* Timer started when sending the REQUEST PDP CONTEXT ACTIVATION message to the UE */
	double	                 		trab_assgt                                      ;	/* Timer started when sending the RAB Assignment Request message */
	double	                 		proc_time                                       ;	/* Timer that keeps track of processing time in the CN */
	int**	                  		count_service_request                           ;	/* Keeps track of the number of service request message	 */
	                        		                                                	/* received per PTMSI and per QoS.						                 */
	int	                    		max_nb_retry_on_timer_expiry                    ;	/* Maximum number of times a signaling message is resent	 */
	                        		                                                	/* on expiry of its timer. This value is defined in the		 */
	                        		                                                	/* model attributes of this process.						                */
	OmsT_Aa_Address_Handle	 		imsi_addr_pool_hdl                              ;	/* Handle to the global IMSI address pool.					 */
	NatoT_Table_Handle	     		fast_ip_addr_table_hdl                          ;	/* Handle to the fast IP address lookup table used to		    */
	                        		                                                	/* determine the P-TMSI of the UE given its IP address in	 */
	                        		                                                	/* the downlink direction.									                        */
	Boolean	                		ltrace_active                                   ;	/* This will have 'OPC_TRUE' if ODB has set a label trace for */
	                        		                                                	/* this module and 'OPC_FALSE' if ODB has either unset all    */
	                        		                                                	/* label traces for this module or never set any in the first */
	                        		                                                	/* place.                                                     */
	Stathandle	             		tot_nb_req_queued                               ;	/* Statistic handle used to record the total	 */
	                        		                                                	/* number of requests queued during 			       */
	                        		                                                	/* admission control.							                  */
	Stathandle	             		tot_nb_req_granted                              ;	/* Statistic handle used to record the total	 */
	                        		                                                	/* number of requests granted during 			      */
	                        		                                                	/* admission control.							                  */
	Stathandle	             		tot_nb_req_released                             ;	/* Statistic handle used to record the total	  */
	                        		                                                	/* number of requests released normally (i.e.	 */
	                        		                                                	/* not preempted) during admission control.		  */
	Stathandle	             		nb_req_queued[UMTSC_NUM_QOS_CLASSES]            ;	/* Statistic handle used to record the number	 */
	                        		                                                	/* of requests queued for each quality of		    */
	                        		                                                	/* class during admission control.				         */
	Stathandle	             		nb_req_granted[UMTSC_NUM_QOS_CLASSES]           ;	/* Statistic handle used to record the number	 */
	                        		                                                	/* of requests granted for each quality of		   */
	                        		                                                	/* class during admission control.				         */
	Stathandle	             		nb_req_released[UMTSC_NUM_QOS_CLASSES]          ;	/* Statistic handle used to record the number	 */
	                        		                                                	/* of requests released for each quality of		  */
	                        		                                                	/* class during admission control.				         */
	Stathandle	             		ran_to_cn_delay[UMTSC_NUM_QOS_CLASSES]          ;	/* Statistic handle used to record the delay	   */
	                        		                                                	/* between the utran and core network per QoS.	 */
	Stathandle	             		cn_to_cn_delay[UMTSC_NUM_QOS_CLASSES]           ;	/* Statistic handle used to record the delay	 */
	                        		                                                	/* between two core networks.			              */
	Stathandle	             		ran_to_cn_delay_per_atm[(8*UMTSC_NUM_QOS_CLASSES)];	/* Statistic handle used to record the delay	 */
	                        		                                                	/* between the utran and core network per atm */
	                        		                                                	/* link per quality of service.					          */
	int*	                   		attached_ue_index_array                         ;	/* The array that is used to map from the global index of an	    */
	                        		                                                	/* IMSI to the internal index of that UE for this SGSN module.	  */
	                        		                                                	/* It will be used to check whether a certain UE is attached to	 */
	                        		                                                	/* this CN, and if yes what is its internal ID to retrieve its	  */
	                        		                                                	/* file.														                                           */
	int	                    		max_imsi_count                                  ;	/* The simulation will assign this a value once during the init */
	                        		                                                	/* phase with the number of UEs this SGSN can support.          */
	int	                    		nt_delay_subq                                   ;	/* The index of the subqueue that is used to buffer non-IP data	 */
	                        		                                                	/* packets to model their Internet network delay.				            */
	OmsT_Dist_Handle	       		nt_delay_dist_hdl                               ;	/* Distribution pointer used to determine the network delay		 */
	                        		                                                	/* which is applied only to non-IP packets to model Internet	 */
	                        		                                                	/* delay.														                                       */
	int	                    		attached_ue_count                               ;	/* This stores the number of UEs this CN currently services. */
	Log_Handle	             		log_handle                                      ;	/* This serves as the handle to the simulation log file to 	 */
	                        		                                                	/* enable this model to write log file entries.            	 */
	char	                   		my_name[96]                                     ;	/* Name of the node using the node model which has a module */
	                        		                                                	/* using this process module.                               */
	Boolean	                		debug_mode                                      ;	/* Flag that indicates whether the simulation is running in	 */
	                        		                                                	/* debug mode.												                                   */
	IpT_Address	            		sgsn_iface_ip_addr                              ;
	Boolean	                		ip_module                                       ;
	int	                    		gsn_id                                          ;
	Boolean	                		sgsn_enable                                     ;
	int	                    		max_pdp_tunnels                                 ;
	int*	                   		pdp_tunnels_count                               ;
	Prohandle	              		ggsn_gtp_proc_handle                            ;
	int	                    		pdp_tunnels_local_count                         ;
	int	                    		gtp_layer_input_strm                            ;
	int	                    		gtp_layer_output_strm                           ;
	Objid	                  		gtp_layer_objid                                 ;
	double	                 		t3386                                           ;	/* Timer started when sending the MODIFY PDP CONTEXT */
	                        		                                                	/* REQUEST message to the UE 						                  */
	Stathandle	             		tot_nb_req_negotiated                           ;	/* Statistic handle used to record the total		      */
	                        		                                                	/* number of requests negotiated during	admission 	 */
	                        		                                                	/* control.							                                  */
	Stathandle	             		tot_nb_req_renegotiated                         ;	/* Statistic handle used to record the total		 */
	                        		                                                	/* number of requests renegotiated.					       */
	Stathandle	             		tot_nb_req_rejected                             ;	/* Statistic handle used to record the total		    */
	                        		                                                	/* number of requests rejected during	admission 	 */
	                        		                                                	/* control.							                                */
	Stathandle	             		nb_req_negotiated[UMTSC_NUM_QOS_CLASSES]        ;	/* Statistic handle used to record the total		      */
	                        		                                                	/* number of requests negotiated for each quality 	 */
	                        		                                                	/* of class during admission.						                 */
	Stathandle	             		nb_req_renegotiated[UMTSC_NUM_QOS_CLASSES]      ;	/* Statistic handle used to record the total		      */
	                        		                                                	/* number of requests renegotiated for each quality */
	                        		                                                	/* of class.										                              */
	Stathandle	             		nb_req_rejected[UMTSC_NUM_QOS_CLASSES]          ;	/* Statistic handle used to record the total		    */
	                        		                                                	/* number of requests rejected for each quality 	 */
	                        		                                                	/* of class during admission.						               */
	Stathandle	             		pf_curr_req_renegotiated                        ;	/* Statistic handle used to record the percent 	 */
	                        		                                                	/* of the reuqest under renegotiation over all	  */
	                        		                                                	/* current requests.							                      */
	Stathandle	             		pf_curr_req_renegotiated_qos[UMTSC_NUM_QOS_CLASSES];	/* Statistic handle used to record the percent 	 */
	                        		                                                	/* of the reuqest under renegotiation over all	  */
	                        		                                                	/* current requests for each quality of class.	  */
	Stathandle	             		local_pdp_mod_delay                             ;	/* Statistic handle used to record the delay of	 */
	                        		                                                	/* PDP CONTEXT MODIFICATION process.			          */
	int	                    		count_curr_rab_req[UMTSC_NUM_QOS_CLASSES]       ;	/* Keeps track of the number of current RAB requests */
	                        		                                                	/* received per QoS.								                         */
	int	                    		count_tot_curr_rab_req                          ;	/* Keeps track of the total number of current RAB 	 */
	                        		                                                	/* requests											                              */
	} umts_sgsn_state;

#define pkptr_arvl_f            		op_sv_ptr->pkptr_arvl_f
#define pdp_context_f           		op_sv_ptr->pdp_context_f
#define rab_setup_f             		op_sv_ptr->rab_setup_f
#define self_id                 		op_sv_ptr->self_id
#define node_id                 		op_sv_ptr->node_id
#define subnet_id               		op_sv_ptr->subnet_id
#define discovered_proc_records_lptr		op_sv_ptr->discovered_proc_records_lptr
#define ip_module_objid         		op_sv_ptr->ip_module_objid
#define ip_strm_objid           		op_sv_ptr->ip_strm_objid
#define process_record_hdl      		op_sv_ptr->process_record_hdl
#define my_cn_id                		op_sv_ptr->my_cn_id
#define ue_profile              		op_sv_ptr->ue_profile
#define ms_status               		op_sv_ptr->ms_status
#define t3350                   		op_sv_ptr->t3350
#define t3385                   		op_sv_ptr->t3385
#define trab_assgt              		op_sv_ptr->trab_assgt
#define proc_time               		op_sv_ptr->proc_time
#define count_service_request   		op_sv_ptr->count_service_request
#define max_nb_retry_on_timer_expiry		op_sv_ptr->max_nb_retry_on_timer_expiry
#define imsi_addr_pool_hdl      		op_sv_ptr->imsi_addr_pool_hdl
#define fast_ip_addr_table_hdl  		op_sv_ptr->fast_ip_addr_table_hdl
#define ltrace_active           		op_sv_ptr->ltrace_active
#define tot_nb_req_queued       		op_sv_ptr->tot_nb_req_queued
#define tot_nb_req_granted      		op_sv_ptr->tot_nb_req_granted
#define tot_nb_req_released     		op_sv_ptr->tot_nb_req_released
#define nb_req_queued           		op_sv_ptr->nb_req_queued
#define nb_req_granted          		op_sv_ptr->nb_req_granted
#define nb_req_released         		op_sv_ptr->nb_req_released
#define ran_to_cn_delay         		op_sv_ptr->ran_to_cn_delay
#define cn_to_cn_delay          		op_sv_ptr->cn_to_cn_delay
#define ran_to_cn_delay_per_atm 		op_sv_ptr->ran_to_cn_delay_per_atm
#define attached_ue_index_array 		op_sv_ptr->attached_ue_index_array
#define max_imsi_count          		op_sv_ptr->max_imsi_count
#define nt_delay_subq           		op_sv_ptr->nt_delay_subq
#define nt_delay_dist_hdl       		op_sv_ptr->nt_delay_dist_hdl
#define attached_ue_count       		op_sv_ptr->attached_ue_count
#define log_handle              		op_sv_ptr->log_handle
#define my_name                 		op_sv_ptr->my_name
#define debug_mode              		op_sv_ptr->debug_mode
#define sgsn_iface_ip_addr      		op_sv_ptr->sgsn_iface_ip_addr
#define ip_module               		op_sv_ptr->ip_module
#define gsn_id                  		op_sv_ptr->gsn_id
#define sgsn_enable             		op_sv_ptr->sgsn_enable
#define max_pdp_tunnels         		op_sv_ptr->max_pdp_tunnels
#define pdp_tunnels_count       		op_sv_ptr->pdp_tunnels_count
#define ggsn_gtp_proc_handle    		op_sv_ptr->ggsn_gtp_proc_handle
#define pdp_tunnels_local_count 		op_sv_ptr->pdp_tunnels_local_count
#define gtp_layer_input_strm    		op_sv_ptr->gtp_layer_input_strm
#define gtp_layer_output_strm   		op_sv_ptr->gtp_layer_output_strm
#define gtp_layer_objid         		op_sv_ptr->gtp_layer_objid
#define t3386                   		op_sv_ptr->t3386
#define tot_nb_req_negotiated   		op_sv_ptr->tot_nb_req_negotiated
#define tot_nb_req_renegotiated 		op_sv_ptr->tot_nb_req_renegotiated
#define tot_nb_req_rejected     		op_sv_ptr->tot_nb_req_rejected
#define nb_req_negotiated       		op_sv_ptr->nb_req_negotiated
#define nb_req_renegotiated     		op_sv_ptr->nb_req_renegotiated
#define nb_req_rejected         		op_sv_ptr->nb_req_rejected
#define pf_curr_req_renegotiated		op_sv_ptr->pf_curr_req_renegotiated
#define pf_curr_req_renegotiated_qos		op_sv_ptr->pf_curr_req_renegotiated_qos
#define local_pdp_mod_delay     		op_sv_ptr->local_pdp_mod_delay
#define count_curr_rab_req      		op_sv_ptr->count_curr_rab_req
#define count_tot_curr_rab_req  		op_sv_ptr->count_tot_curr_rab_req

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	umts_sgsn_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((umts_sgsn_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
umts_cn_statistics_init ()
	{
	int			i, j;
	
	/** This functions initializes various statistics that will be collected at the		**/
	/** core network.																	**/
	FIN (umts_cn_statistics_init ());
	
	tot_nb_req_queued = op_stat_reg ("UMTS CN.Total Number Requests Queued", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tot_nb_req_granted = op_stat_reg ("UMTS CN.Total Number Requests Granted", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tot_nb_req_released = op_stat_reg ("UMTS CN.Total Number Requests Released", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tot_nb_req_negotiated = op_stat_reg ("UMTS CN.Total Number Requests Negotiated", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tot_nb_req_renegotiated = op_stat_reg ("UMTS CN.Total Number Requests Renegotiated", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tot_nb_req_rejected = op_stat_reg ("UMTS CN.Total Number Requests Rejected", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	pf_curr_req_renegotiated = op_stat_reg ("UMTS CN.Percent of Total Renegotiated RABs", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_pdp_mod_delay = op_stat_reg ("UMTS CN.PDP Context Modification Delay (sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	
	for (i = 0; i < UMTSC_NUM_QOS_CLASSES; i++)
		{
		nb_req_queued[i] = op_stat_reg ("UMTS CN (PER QOS).Number Requests Queued", i, OPC_STAT_LOCAL);
		nb_req_granted[i] = op_stat_reg ("UMTS CN (PER QOS).Number Requests Granted", i, OPC_STAT_LOCAL);
		nb_req_released[i] = op_stat_reg ("UMTS CN (PER QOS).Number Requests Released", i, OPC_STAT_LOCAL);
		ran_to_cn_delay[i] = op_stat_reg ("UMTS CN (PER QOS).Total UTRAN-CN Delay (sec)", i, OPC_STAT_LOCAL);
		cn_to_cn_delay[i] = op_stat_reg ("UMTS CN (PER QOS).CN-CN Delay (sec)", i, OPC_STAT_LOCAL);
		nb_req_negotiated[i] = op_stat_reg ("UMTS CN (PER QOS).Number Requests Negotiated", i, OPC_STAT_LOCAL);
		nb_req_renegotiated[i] = op_stat_reg ("UMTS CN (PER QOS).Number Requests Renegotiated", i, OPC_STAT_LOCAL);
		nb_req_rejected[i] = op_stat_reg ("UMTS CN (PER QOS).Number Requests Rejected", i, OPC_STAT_LOCAL);
		pf_curr_req_renegotiated_qos[i] = op_stat_reg ("UMTS CN (PER QOS).Percent of Renegotiated RABs", i, OPC_STAT_LOCAL);
		}

	op_stat_annotate (nb_req_queued [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	op_stat_annotate (nb_req_granted [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	op_stat_annotate (nb_req_released [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	op_stat_annotate (ran_to_cn_delay [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	op_stat_annotate (cn_to_cn_delay [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	op_stat_annotate (nb_req_negotiated [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	op_stat_annotate (nb_req_renegotiated [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	op_stat_annotate (nb_req_rejected [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	op_stat_annotate (pf_curr_req_renegotiated_qos [UMTSC_QOS_SIG_INDEX], "Signaling DCH");
	
	for (i = 0; i < 8; i++)
		{
		for (j = 0; j < UMTSC_NUM_QOS_CLASSES; j++)
			ran_to_cn_delay_per_atm[(UMTSC_NUM_QOS_CLASSES*i + j)] = op_stat_reg ("UMTS CN (PER QOS).UTRAN-CN Delay per ATM Link per QoS (sec)", (UMTSC_NUM_QOS_CLASSES*i + j), OPC_STAT_LOCAL);
		op_stat_annotate (ran_to_cn_delay_per_atm[(UMTSC_NUM_QOS_CLASSES*i + UMTSC_QOS_SIG_INDEX)], "Signaling_DCH");
		}
	
	FOUT;
	}

static UmtsT_Cn_Ue_Profile*
umts_cn_ue_profile_create (void)
	{
	UmtsT_Cn_Ue_Profile*	profile_ptr;
	int						j;
	
	/** Creates, initializes and returns a UE profile. It is called when an UE is		**/
	/** attached to create its record.													**/
	FIN (umts_cn_ue_profile_create (void));

	/* Allocate memory for the profile and initialize the profile.						*/
	profile_ptr = (UmtsT_Cn_Ue_Profile *) op_prg_mem_alloc (sizeof (UmtsT_Cn_Ue_Profile));
	profile_ptr->imsi       		 = OMSC_AA_UNINIT_ADDR;
	profile_ptr->attached_ue_id      = NOT_ATTACHED;
	profile_ptr->attach_f      	  	 = OPC_FALSE;
	profile_ptr->ms_status_f   	  	 = DETACHED;
	profile_ptr->follow_on_req		 = OPC_FALSE;
	profile_ptr->attach_accept_pkptr = OPC_NIL;

	/* Also initialize the PDP profiles for each QoS.									*/
	for (j = 0; j < UMTSC_NUM_QOS_CLASSES; j++)
		{
		profile_ptr->pdp_profile[j].pdp_addr                              = -1;
		profile_ptr->pdp_profile[j].pdp_type                              = -1;
		profile_ptr->pdp_profile[j].pdp_state                             = UmtsC_Inactive;
		profile_ptr->pdp_profile[j].qos.traffic_class                     = -1;
		profile_ptr->pdp_profile[j].qos.delivery_order                    = -1;
		profile_ptr->pdp_profile[j].qos.delivery_erroneous_SDU            = -1;
		profile_ptr->pdp_profile[j].qos.max_SDU_size                      = -1;
		profile_ptr->pdp_profile[j].qos.max_bitrate_uplink                = -1;
		profile_ptr->pdp_profile[j].qos.max_bitrate_downlink              = -1;
		profile_ptr->pdp_profile[j].qos.block_error_rate                  = -1;
		profile_ptr->pdp_profile[j].qos.transfer_delay                    = -1;
		profile_ptr->pdp_profile[j].qos.priority.priority_level           = -1;
		profile_ptr->pdp_profile[j].qos.priority.preemption_capability    = -1;
		profile_ptr->pdp_profile[j].qos.priority.preemption_vulnerability = -1;
		profile_ptr->pdp_profile[j].qos.priority.queuing_allowed          = -1;
		profile_ptr->pdp_profile[j].awaiting_rab                      	  = OPC_FALSE;
		profile_ptr->pdp_profile[j].tunnel_ready						  =	OPC_FALSE;
		profile_ptr->pdp_profile[j].rab_setup_f_attr                      = OPC_FALSE;
		profile_ptr->pdp_profile[j].awaiting_tunnel                    	  = OPC_FALSE;
		profile_ptr->pdp_profile[j].nsapi                                 = -1;
		profile_ptr->pdp_profile[j].rab_id                                = -1;
		profile_ptr->pdp_profile[j].gtp_snd                               = 0;
		profile_ptr->pdp_profile[j].gtp_snu                               = 0;
		profile_ptr->pdp_profile[j].pdcp_snd                              = 0;
		profile_ptr->pdp_profile[j].pdcp_snu                              = 0;
		profile_ptr->pdp_profile[j].locked	                              = OPC_FALSE;
		profile_ptr->pdp_profile[j].req_pdp_act_pkptr					  = OPC_NIL;
		profile_ptr->pdp_profile[j].qos.guaranteed_bitrate_uplink         = -1;
		profile_ptr->pdp_profile[j].qos.guaranteed_bitrate_downlink       = -1;
		profile_ptr->pdp_profile[j].qos.current_bitrate_uplink         	  = -1;
		profile_ptr->pdp_profile[j].qos.current_bitrate_downlink       	  = -1;
		profile_ptr->pdp_profile[j].mod_pdp_req_pkptr					  = OPC_NIL;
		profile_ptr->pdp_profile[j].rab_renegotiated					  = OPC_FALSE;
		}
	
	FRET (profile_ptr);
	}


static void
umts_cn_ue_count_increment (unsigned int imsi)
	{
	char str1[256];
	char str2[256];

	/** Increment the count for the number of UEs this CN currently services.  If		**/
	/** adding another UE will increase the number of currenty attached number of UEs	**/
	/** to exceed the maximum allowed, end the simulation and log an error message.		**/
	FIN (umts_cn_ue_count_increment (imsi));

	/* If we've reached the limit of UEs this CN can support, do not allow the UE that	*/
	/* sent this to attach.                                                      		*/
	if (attached_ue_count >= max_imsi_count)
		{
		/* Print an ltrace message if ODB has set the trace.                          	*/
		if (ltrace_active)
			{
			sprintf (str1, "CN: UE of IMSI(%d) attached request rejected;", imsi);
			sprintf (str2, "this would exeed the number of UEs the CN could support");
			op_prg_odb_print_minor (str1, str2, OPC_NIL);
			}

		/* Write an entry to the simulation log.                                      	*/
		op_prg_log_entry_write (log_handle,
			"SYMPTOM(S):                               \n"
			"  1. The CN %s will not process the attach\n"
			"  request of UE with IMSI %d.             \n"
			"                                          \n"
			"CAUSE(S):                                 \n"
			"  1. The CN %s currently services the     \n"
			"  maximum number of UEs it can support,   \n"
			"  %d.                                     \n"
			"                                          \n"
			"SUGGESTION(S):                            \n"
			"  1. Move UE of IMSI %d closer to the     \n"
			"  UTRAN of another CN so that it will     \n"
			"  attempt to attach to a CN that may not  \n"
			"  service the full number of UEs it can   \n"
			"  support.                                \n"
			"  2. Increase the queue count for the CN  \n"
			"  on which UE of IMSI %d tries to camp to \n"
			"  increase that CNs UE capacity.          \n"
			"  3. Add another CN to support more UEs   \n"
			"  including UE of IMSI %d.                \n",
			my_name, imsi, my_name, max_imsi_count, imsi, imsi, imsi);

		sprintf (str1, "CN %s has received attach requests from more UEs than it can support.", my_name);
		sprintf (str2, "This CN can support up to %d UEs.  See the simulation log for details", max_imsi_count);
		op_sim_end (str1, str2, "", "");
		}
	else
		{
		attached_ue_count++;
		}

	FOUT;
	}

static int
umts_cn_ue_id_get (int ptmsi)
	{
	int		ue_id;
	char	err_str [64];
	
	/** This function returns the internal ID of the attached UE whose IMSI/P-TMSI is	**/
	/** given.																			**/
	FIN (umts_cn_ue_id_get (ptmsi));
	
	/* Obtain the UE ID from UE address index, which is obtained from global IMSI		*/
	/* address pool.																	*/
	ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
	
	/* Check for possible errors.														*/
	if (ue_id < 0 || ue_id >= attached_ue_count)
		{
		sprintf (err_str, "Cannot obtain UE ID for the P-TMSI %d.", ptmsi);
		umts_cn_sim_end (err_str, "This UE is not attached to this CN node.", "");
		}
	
	FRET (ue_id);
	}

static unsigned int
umts_cn_ptmsi_from_ip_addr_obtain (unsigned int dest_addr)
	{
	unsigned int	ptmsi;
	int				fast_addr;

	/** This function returns the P-TMSI of UE whose IP (PDP) address is provided. It	**/
	/** searches the global fast IP address table where P-TMSI is also recorded as the	**/
	/** lower layer address.															**/
	FIN (umts_cn_ptmsi_from_ip_addr_obtain (dest_addr));
	
	/* Obtain the fast address of UE's IP address.										*/
	fast_addr = nato_table_address_to_index (fast_ip_addr_table_hdl, dest_addr, 0);
	if (fast_addr == NATOC_INDEX_INVALID)
		op_sim_end ("Error: The provided PDP/IP address ", "", " is not found in the topology table.", "");
   
	/* Obtain the lower layer address under this fast address and return it.			*/
	ptmsi = (unsigned int) nato_table_lower_layer_address_lookup (fast_ip_addr_table_hdl, fast_addr, PTMSI_ADDR_TYPE);
   	FRET (ptmsi);
	}

static Packet*
umts_sgsn_packet_and_ici_copy (Packet* pkptr)
	{
	Packet*		copy_pkptr;
	Ici*		copy_iciptr;
	Ici*		orig_iciptr;
	int			int_data;
	
	/** This function creates a copy of the given packet together with a copy of the	**/
	/** ICI that is associated with the input packet. Created packet with created ICI	**/
	/** is returned.																	**/
	FIN (umts_sgsn_packet_and_ici_copy (pkptr));
	
	/* Create a copy of the packet and a new ICI.										*/
	copy_pkptr  = op_pk_copy (pkptr);
	copy_iciptr = op_ici_create ("umts_control_pkt_ici");
	
	/* Extract the ICI from input packet and copy its contents into the new ICI. Only	*/
	/* the ICI fields that are used with the RAB Assignment Request packets are copied.	*/
	orig_iciptr = op_pk_ici_get (pkptr);
	op_ici_attr_get (orig_iciptr, "qos",       &int_data);
	op_ici_attr_set (copy_iciptr, "qos",       int_data);
	op_ici_attr_get (orig_iciptr, "src_imsi",  &int_data);
	op_ici_attr_set (copy_iciptr, "src_imsi",  int_data);
	op_ici_attr_get (orig_iciptr, "dest_imsi", &int_data);
	op_ici_attr_set (copy_iciptr, "dest_imsi", int_data);
	op_ici_attr_get (orig_iciptr, "gtp_snd",   &int_data);
	op_ici_attr_set (copy_iciptr, "gtp_snd",   int_data);
	op_ici_attr_get (orig_iciptr, "gtp_snu",   &int_data);
	op_ici_attr_set (copy_iciptr, "gtp_snu",   int_data);
 	op_ici_attr_get (orig_iciptr, "pdcp_snd",  &int_data);
	op_ici_attr_set (copy_iciptr, "pdcp_snd",  int_data);
 	op_ici_attr_get (orig_iciptr, "pdcp_snu",  &int_data);
	op_ici_attr_set (copy_iciptr, "pdcp_snu",  int_data);
	
	/* Associate the copy ICI with the copy packet and return the packet.				*/
	op_pk_ici_set (copy_pkptr, copy_iciptr);
	FRET (copy_pkptr);
	}

static void
umts_cn_pk_send_delayed (Packet *pkptr, UmtsT_Cn_Ue_Profile* ue_profile_ptr)
	{
	int mt;
	
	/** One of two different methods of sending a packet from SGSN to another module is	**/
	/** selcted here, depending if an IP module exists (full stack models) in the 		**/
	/** current node or not (station models). When no IP exsits the the packet is 		**/
	/** simply sent through the appropriate output. When IP is supported the destination**/
	/** of the packet will be the GTP module and the stream interrupt use to send it 	**/
	/** will carry an ici as interface.													**/
	FIN (umts_cn_pk_send_delayed (Packet *pkptr, UmtsT_Cn_Ue_Profile* ue_profile_ptr));

	/* Check if this SGSN node supports IP.												*/
	if (ip_module)
		{
		/* Create and install the ici that will be carried to the GTP layer module.		*/
		umts_gtp_support_iface_ici_create_install (IPC_ADDR_INVALID, ue_profile_ptr->srnc_ip_addr, UMTSC_QOS_0, -1);

		/* PDP Context Accept sent with no delay.										*/
		op_pk_nfd_get (pkptr, "message_id", &mt);
		
		/* Send the packet to the GTP module.											*/
		if (mt == UmtsC_Gsm_Activate_PDP_Accept)
			{
			op_pk_send_delayed (pkptr, gtp_layer_output_strm, 0.0);
			}
		else
			{
			op_pk_send_delayed (pkptr, gtp_layer_output_strm, proc_time);
			}
		
		/* Uninstall the ici.															*/
		op_ici_install (OPC_NIL);
		}
	else
		{
		/* Send the packet to UTRAN that is serving to UE, which sent the request.		*/
		op_pk_send_delayed (pkptr, ue_profile_ptr->strm_index, proc_time);
		}

	FOUT;
	}

static void
umts_cn_rab_assgt_req_send (int ptmsi, int qos, double current_time, Boolean modify_rab)
	{
	Packet*					pkptr;
	Ici*					pdu_iciptr;
	UmtsT_Cn_Ue_Profile*	ue_profile_ptr;
	UmtsT_Cn_Pdp_Profile*	pdp_profile_ptr;
	UmtsT_Qos_Profile*		qos_profile_ptr;
	char					str1[256];
	int						imsi_index;
	
	/** This function formats and sends a RAB ASSIGNMENT REQUEST (SETUP) message to		**/
	/** the UTRAN on receipt of the ACTIVATE PDP CONTEXT REQUEST message (25.413).		**/
	/** This function is enhanced to send a RAB ASSIGNMENT REQUEST (MODIFY) message.	**/
	FIN (umts_cn_rab_assgt_req_send (ptmsi, qos, current_time));
	
	/* Determine the internal ID of the UE using its P-TMSI, and retrieve its record.	*/
	imsi_index = oms_aa_address_find (imsi_addr_pool_hdl, ptmsi);
	ue_profile_ptr  = ue_profile [attached_ue_index_array [imsi_index]];
	pdp_profile_ptr = &(ue_profile_ptr->pdp_profile [qos]);

	/* Create the request message and its ICI.											*/
	pkptr = op_pk_create_fmt ("umts_ranap_rab_assgn_req_setup");
	pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
	op_pk_nfd_set (pkptr, "message_id", UmtsC_Ranap_RAB_Assignment_Request);
	
	/* For simulation purposes.                                                 		*/
	op_ici_attr_set (pdu_iciptr, "src_imsi",  ptmsi);
	op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
	op_ici_attr_set (pdu_iciptr, "qos", qos);

	/* RAB ID uniquely identifies the radio	access bearer over 1 Iu connection.			*/
	/* RAB ID shall remain the same for duration of the RAB. RAB ID=NSAPI       		*/
	/* (see 23.060 p.157)  Do not set RAB ID yet. Wait for RAB ASSGT RESPONSE.  		*/
	op_pk_nfd_set (pkptr, "RAB_id",   pdp_profile_ptr->nsapi);
	if (modify_rab == OPC_FALSE)
		/* This request is used to setup a RAB.											*/
		op_pk_nfd_set (pkptr, "RAB_type", UmtsC_Rab_Setup);
	else
		/* This requeset is used to modify a RAB.										*/
		op_pk_nfd_set (pkptr, "RAB_type", UmtsC_Rab_Modified);

	/* Set the RAB parameters.															*/
	qos_profile_ptr = (UmtsT_Qos_Profile *) op_prg_mem_alloc (sizeof(UmtsT_Qos_Profile));
	(*qos_profile_ptr) = pdp_profile_ptr->qos;
	if (modify_rab == OPC_TRUE)
		{
		/* Modify an existing RAB and use the intended QoS parameter instead.			*/
		qos_profile_ptr->current_bitrate_uplink = pdp_profile_ptr->qos_neg.bitrate_uplink;
		qos_profile_ptr->current_bitrate_downlink = pdp_profile_ptr->qos_neg.bitrate_downlink;
		}
	else 
		{
		/* Setup a new RAB and use the desired QoS parameter.							*/
		qos_profile_ptr->current_bitrate_uplink = qos_profile_ptr->max_bitrate_uplink;
		qos_profile_ptr->current_bitrate_downlink = qos_profile_ptr->max_bitrate_downlink;
		}
	op_pk_nfd_set (pkptr, "RAB_parameters", qos_profile_ptr, op_prg_mem_copy_create, op_prg_mem_free, sizeof (UmtsT_Qos_Profile));

	/* For GTP-U PDU, set user plane mode to transparent.								*/
	pdp_profile_ptr->up_mode = UmtsC_Transparent;
	op_pk_nfd_set (pkptr, "up_mode", UmtsC_Transparent);

	/* TEID is assigned based on NSAPI and IMSI (or RAB ID and IMSI in Iu case).		*/
	pdp_profile_ptr->teid_iu = ptmsi + (pdp_profile_ptr->rab_id * 100000000);
	op_pk_nfd_set (pkptr, "TEID", pdp_profile_ptr->teid_iu);

	/* Include all sequence numbers.													*/
	op_ici_attr_set (pdu_iciptr, "gtp_snd",  pdp_profile_ptr->gtp_snd);
	op_ici_attr_set (pdu_iciptr, "gtp_snu",  pdp_profile_ptr->gtp_snu);
	op_ici_attr_set (pdu_iciptr, "pdcp_snd", pdp_profile_ptr->pdcp_snd);
	op_ici_attr_set (pdu_iciptr, "pdcp_snu", pdp_profile_ptr->pdcp_snu);

	/* Associate the ICI with the packet.												*/
	op_pk_ici_set (pkptr, pdu_iciptr);
		
	/* Keep a copy of the packet in the PDP record for retransmissions.					*/
	if (pdp_profile_ptr->rab_assgt_req_pkptr != OPC_NIL)
		umts_support_packet_and_ici_destroy (pdp_profile_ptr->rab_assgt_req_pkptr);
	pdp_profile_ptr->rab_assgt_req_pkptr = umts_sgsn_packet_and_ici_copy (pkptr);

	/* Send the packet to UTRAN that is serving to UE, which sent the request.			*/
	umts_cn_sig_msg_queue (pkptr, ue_profile_ptr, qos);

	/* If a release was occurring, it may not have gone through yet.  Make sure to		*/
	/* cancel existing event.  Possibly should delete backup packet as well before it	*/
	/* is reassigned above, and same in function for sending rab_release.				*/
	if (op_ev_valid (ue_profile_ptr->pdp_profile[qos].trab_assgt_evh))
		{
		/* Cancel the old timer.														*/
		op_ev_cancel (ue_profile_ptr->pdp_profile[qos].trab_assgt_evh);
		}
	
	/* Schedule the expiry of timer TRabAssgt.											*/
	pdp_profile_ptr->trab_assgt_evh = op_intrpt_schedule_self (current_time + trab_assgt, 
		UmtsC_Cn_Trab_Assgt + ue_profile_ptr->attached_ue_id + (qos << MASK_ID_BITS));

	/* Print a debug statement if enabled.												*/
	if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
		{
		sprintf (str1, "SGSN: Just sent RAB ASSIGNMENT REQUEST (SETUP) to UTRAN (UE%d, t=%f).", 
			ptmsi, current_time);
		op_prg_odb_print_minor (str1, OPC_NIL);
		}
	
	FOUT;
	}

static void
umts_cn_rab_assgt_req_release (int ptmsi, int qos, int rab_id, UmtsT_Ranap_Cause_Value cause, double current_time)
	{
	Packet*					pkptr;
	Ici*					pdu_iciptr;
	int						imsi_index;
	UmtsT_Cn_Ue_Profile*	ue_profile_ptr;
	char					str1[128];
	
	/** This function formats and sends a RAB ASSIGNMENT REQUEST message of type		**/
	/** 'release' to the UTRAN															**/
	FIN (umts_cn_rab_assgt_req_release (ptmsi, qos, rab_id, cause, current_time));
	
	pkptr = op_pk_create_fmt ("umts_ranap_rab_assgn_req_release");
	op_pk_nfd_set (pkptr, "message_id", UmtsC_Ranap_RAB_Assignment_Request);
	op_pk_nfd_set (pkptr, "RAB_id",     rab_id);
	op_pk_nfd_set (pkptr, "cause",      cause);
	op_pk_nfd_set (pkptr, "RAB_type",   UmtsC_Rab_Released);

	/* Create the ICI that will be carried by the packet and update its fields.			*/
	pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
	op_ici_attr_set (pdu_iciptr, "qos",       qos);
	op_ici_attr_set (pdu_iciptr, "src_imsi",  ptmsi);
	op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
	op_pk_ici_set (pkptr, pdu_iciptr);

	/* Access the UE's record and increment the retry count.							*/
	imsi_index = oms_aa_address_find (imsi_addr_pool_hdl, ptmsi);
	ue_profile_ptr  = ue_profile [attached_ue_index_array [imsi_index]];

	/* Check if this RAB release was already started. If that is the case, it means 	*/
	/* that RNC overwrote the previous RAB release request due to a new preemtion event	*/
	/* that	happened to the same channel. 												*/
	if (op_ev_valid (ue_profile_ptr->pdp_profile[qos].trab_assgt_evh))
		{
		/* Cancel the old timer.														*/
		op_ev_cancel (ue_profile_ptr->pdp_profile[qos].trab_assgt_evh);
		}
	
	/* Set the retry counter to indicate that this is the first attempt.				*/
	ue_profile_ptr->pdp_profile[qos].retry_count = 0;				

	/* Keep a copy of the packet in the PDP record for retransmissions.					*/
	ue_profile_ptr->pdp_profile[qos].rab_assgt_req_pkptr = umts_sgsn_packet_and_ici_copy (pkptr);

	/* Send the packet to the serving UTRAN.											*/
	umts_cn_sig_msg_queue (pkptr, ue_profile_ptr, qos);

	/* Schedule the expiry of timer TRabAssgt.											*/
	ue_profile_ptr->pdp_profile[qos].trab_assgt_evh = op_intrpt_schedule_self (current_time + trab_assgt, 
		UmtsC_Cn_Trab_Assgt + ue_profile_ptr->attached_ue_id + (qos << MASK_ID_BITS));

	/* Print a debug statement if enabled.												*/
	if (ltrace_active)
		{
		sprintf (str1, "SGSN: Just sent RAB ASSIGNMENT REQUEST (RELEASE) to UTRAN (UE%d, t=%f).", 
			ptmsi, current_time);
		op_prg_odb_print_minor (str1, OPC_NIL);
		}
	
	FOUT;
	}

static void
umts_cn_rab_assgt_req_copy_destroy (UmtsT_Cn_Pdp_Profile* pdp_profile_ptr)
	{
	/** This function destroys the copy of the RANAP RAB Assignment Request Message		**/
	/** kept in the given PDP record for retransmissions together with its ICI and		**/
	/** resets the retry count.															**/
	FIN (umts_cn_rab_assgt_req_copy_destroy (pdp_profile_ptr));
	
	/* If the RAB Assignemt Request packet is valid, destroy it.						*/
	if (pdp_profile_ptr->rab_assgt_req_pkptr != OPC_NIL)
		{
		/* Destroy the copy packet together with its ICI.								*/
		umts_support_packet_and_ici_destroy (pdp_profile_ptr->rab_assgt_req_pkptr);
		pdp_profile_ptr->rab_assgt_req_pkptr = OPC_NIL;
		}
						
	/* Reset retry counter to 0 on successfull release or setup indicated in the RAB	*/
	/* ASSIGNMENT RESPONSE message.														*/
	pdp_profile_ptr->retry_count = 0;

	FOUT;
	}

static void
umts_cn_req_pdp_act_send (int ptmsi, int qos, UmtsT_Cn_Ue_Profile* ue_profile_ptr, double current_time)
	{
	Packet		*pkptr;
	Ici*		pdu_iciptr;
	
	/** This function formats and sends a REQUEST PDP CONTEXT ACTIVATION message to 	**/
	/** the UTRAN (network initiated pdp context activation).							**/
	FIN (umts_cn_req_pdp_act_send (ptmsi, qos, ue_profile_ptr, current_time));
	
	pkptr = op_pk_create_fmt ("umts_gsm_req_pdp_activation");
	op_pk_nfd_set (pkptr, "message_id", UmtsC_Gsm_Request_PDP_Activation);
	op_pk_nfd_set (pkptr, "pro_dis", UmtsC_GSM);
							
	/* Create the ICI that will carry the information that is simulation specific		*/
	/* along with the packet.															*/
	pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
	op_ici_attr_set (pdu_iciptr, "qos",       qos);
	op_ici_attr_set (pdu_iciptr, "src_imsi",  ptmsi);
	op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
	op_pk_ici_set (pkptr, pdu_iciptr);

	/* Copy packet if SGSN needs to retransmit it later.								*/
	if (ue_profile_ptr->pdp_profile [qos].req_pdp_act_pkptr != OPC_NIL)
		umts_support_packet_and_ici_destroy (ue_profile_ptr->pdp_profile [qos].req_pdp_act_pkptr);
	ue_profile_ptr->pdp_profile [qos].req_pdp_act_pkptr	= umts_sgsn_packet_and_ici_copy (pkptr);
	ue_profile_ptr->pdp_profile [qos].retry_count = 0;

	/* Sends packet to the UTRAN.														*/
	umts_cn_sig_msg_queue (pkptr, ue_profile_ptr, qos);
	
	/* Start timer T3385.																*/
	ue_profile_ptr->pdp_profile [qos].t3385_evh = op_intrpt_schedule_self (current_time + t3385, 
		UmtsC_Cn_T3385 + ue_profile_ptr->attached_ue_id + (qos << MASK_ID_BITS));
	
	FOUT;
	}

static void
umts_cn_act_pdp_accept_send (int ptmsi, int qos, UmtsT_Cn_Ue_Profile* ue_profile_ptr)
	{
	Packet*		   		pkptr;
	Ici*	   			pdu_iciptr;
	UmtsT_Qos_Profile*	qos_profile_ptr;

	/** This functions formats and sends the PDP CONTEXT ACTIVATION ACCEPT message		**/
	/** to the UTRAN.																	**/
	FIN (umts_cn_act_pdp_accept_send (ptmsi, qos, ue_profile_ptr));
	
	pkptr = op_pk_create_fmt ("umts_gsm_activate_pdp_accept");
	op_pk_nfd_set (pkptr, "message_id", UmtsC_Gsm_Activate_PDP_Accept);
	op_pk_nfd_set (pkptr, "pro_dis", UmtsC_GSM); /* GPRS Session Management message.	*/

	qos_profile_ptr = (UmtsT_Qos_Profile *) op_prg_mem_alloc (sizeof (UmtsT_Qos_Profile));
	*qos_profile_ptr = ue_profile_ptr->pdp_profile[qos].qos;
	op_pk_nfd_set (pkptr, "negotiated_QoS", qos_profile_ptr, 
		op_prg_mem_copy_create, op_prg_mem_free, sizeof (UmtsT_Qos_Profile));

	/* For simulation purposes.															*/
	pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
	op_ici_attr_set (pdu_iciptr, "src_imsi", ptmsi);
	op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
	op_pk_ici_set (pkptr, pdu_iciptr);

	/* Send the packet to UE via serving UTRAN.											*/
	umts_cn_sig_msg_queue (pkptr, ue_profile_ptr, qos);

	FOUT;
	}

static void
umts_cn_act_pdp_reject_send (int ptmsi, int qos, UmtsT_Cn_Ue_Profile* ue_profile_ptr, double current_time, int attached_ue_id)
	{
	Packet*		pkptr;
	Ici*		pdu_iciptr;
	char		str1[256];
	
	/** This functions formats and sends a PDP ACTIVATION REJECT message to the UTRAN	**/
	FIN (umts_cn_act_pdp_reject_send (ptmsi, qos, ue_profile_ptr, current_time, attached_ue_id));
	
	pkptr = op_pk_create_fmt ("umts_gsm_activate_pdp_reject");
	op_pk_nfd_set (pkptr, "message_id", UmtsC_Gsm_Activate_PDP_Reject);
	op_pk_nfd_set (pkptr, "pro_dis",    UmtsC_GSM);
	op_pk_nfd_set (pkptr, "SM_cause",   UmtsC_Insufficient_Resources);

	/* Create the ICI that will carry the information that is simulation specific along	*/
	/* with the packet.																	*/
	pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
	op_ici_attr_set (pdu_iciptr, "qos",       qos);
	op_ici_attr_set (pdu_iciptr, "src_imsi",  ptmsi);
	op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
	op_pk_ici_set (pkptr, pdu_iciptr);

	/* Send the signaling packet to the RNC.											*/
	umts_cn_sig_msg_queue (pkptr, ue_profile_ptr, qos);
								
	/* This is an ltrace debug statement.         										*/
	if (ltrace_active)
		{
		sprintf (str1, "SGSN: RAB ASSIGNMENT FAILED for UE%d (qos=%d, t=%f); send ACTIVATE PDP CONTEXT REJECT.", ptmsi, qos, current_time);
		op_prg_odb_print_minor (str1, OPC_NIL);
		}
						
	/* Initialize some variables.														*/
	ue_profile_ptr->pdp_profile[qos].rab_setup_f_attr 	= OPC_FALSE;
	ue_profile_ptr->pdp_profile[qos].rab_id 		  	= -1;
	ue_profile_ptr->pdp_profile[qos].rab_renegotiated 	= OPC_FALSE;
	ue_profile_ptr->pdp_profile[qos].qos.transfer_delay = -1;
	count_service_request[attached_ue_id][qos] 			= 0;
	
	FOUT;
	}

static void
umts_cn_network_packet_buffer (Packet* pkptr)
	{
	double		dequeuing_time;
	
	/** This function handles the buffering of the non-IP data packets within the		**/
	/** surrounding module to model their network delay outside the UMTS network.		**/
	/** Therefore, also it computes the modeled delay and schedules the corresponding	**/
	/** self interrupt.																	**/
	FIN (umts_cn_network_packet_buffer (pkptr));
	
	/* Compute the delay that the packet will experience. It also includes the SGSN		*/
	/* node processing delay.															*/
	dequeuing_time = proc_time + oms_dist_outcome (nt_delay_dist_hdl) + op_sim_time();
	
	/* Insert the packet into the buffer. The buffer is sorted in order to have the		*/
	/* packet that will be dequeued first at the last position.							*/
	op_pk_priority_set (pkptr, dequeuing_time);
	op_subq_pk_insert (nt_delay_subq, pkptr, OPC_QPOS_PRIO);
	
	/* Schedule the self interrupt that indicates the end of processing and network		*/
	/* delays.																			*/
	op_intrpt_schedule_self (dequeuing_time, NETWORK_DELAY_CODE);
	
	FOUT;
	}

static void
umts_cn_sig_msg_queue (Packet* pkptr, UmtsT_Cn_Ue_Profile* ue_profile_ptr, int qos)
	{
	Ici*					pdu_iciptr;
		
	/** Marks signaling messages to manage the Signaling DCH with the proper QoS	**/
	/** to ensure they are not sent on the Signaling DCH.							**/
	FIN (umts_cn_sig_msg_queue (pkptr, ue_profile_ptr, qos));

	if (qos == UMTSC_QOS_SIG_INDEX)
		{
		pdu_iciptr = op_pk_ici_get (pkptr);
		op_ici_attr_set_int32 (pdu_iciptr, "qos", UMTSC_QOS_SIG_INDEX);
		}
	
	umts_cn_pk_send_delayed (pkptr, ue_profile_ptr);
		
	FOUT;
	}

static void
umts_sgsn_hlr_ue_registration (IpT_Address ue_ip_address, IpT_Address sgsn_iface_ip_address)
	{
	char ue_ip_address_str [IPC_ADDR_STR_LEN];
	UmtsT_Hlr_Record*	hlr_record;
	
	/** This function stores the UE information into the Home Locator Register database.**/
	/** This is needed for the core network in order to know the location (SGSN) of 	**/
	/** every mobile.																	**/
	FIN (umts_sgsn_hlr_ue_registration (IpT_Address ue_ip_address, IpT_Address sgsn_iface_ip_address));

	/* Allocate memory for the HLR entry.												*/
	hlr_record = (UmtsT_Hlr_Record *) op_prg_mem_alloc (sizeof (UmtsT_Hlr_Record));
	
	/* Store the HLR record information.												*/
	hlr_record->ue_ip_address 	= ue_ip_address;
	hlr_record->sgsn_ip_address = sgsn_iface_ip_address;
	
	/*  Use the UE IP_ address to create the hash key for this entry to the HLR.		*/
	sprintf (ue_ip_address_str, "%u", ue_ip_address);

	/* Insert the new record into the HLR hash table.									*/
	prg_string_hash_table_item_insert (hlr_dbase_hash_table, ue_ip_address_str, hlr_record, (void **) OPC_NIL);

	FOUT;
	}

static void
umts_sgsn_gtp_tunnel_standby (IpT_Address ue_addr, int qos_type)
	{

	/** This function puts a GTP tunnel in standby mode **/
	/** and decreases the number of active tunnels. It 	**/
	/** directly communicates with the GTP process.		**/
	FIN(umts_sgsn_gtp_tunnel_standby (IpT_Address ue_addr, int qos_type));
	
	/* Decrease the number of active tunnels.			*/
	(*pdp_tunnels_count) = (*pdp_tunnels_count) - 1;

	/* Send the command to the GTP module via remote 	*/
	/* interrupt. Indicate which tunnel will e affected	*/
	/* by specifing the corresponding UE information:	*/
	/* IP address and QoS class. Notice that both uplink*/
	/* and downlink tunnels will be affected.			*/
	umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_TUNNEL_STANDBY, ue_addr, qos_type, IPC_ADDR_INVALID, UMTSC_GTP_NOT_USED, UmtsC_Downlink);
	umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_TUNNEL_STANDBY, ue_addr, qos_type, IPC_ADDR_INVALID, UMTSC_GTP_NOT_USED, UmtsC_Uplink);
	
	FOUT;
	}

static void
umts_sgsn_gtp_tunnel_non_standby (IpT_Address ue_addr, int qos_type)
	{

	/** This function puts a GTP tunnel in active mode	**/
	/** and increases the number of active tunnels. It 	**/
	/** directly communicates with the GTP process.		**/
	FIN(umts_sgsn_gtp_tunnel_non_standby (IpT_Address ue_addr, int qos_type));
	
	/* Increase the number of active tunnels.			*/
	(*pdp_tunnels_count) = (*pdp_tunnels_count) + 1;

	/* Send the command to the GTP module via remote 	*/
	/* interrupt. Indicate which tunnel will e affected	*/
	/* by specifing the corresponding UE information:	*/
	/* IP address and QoS class. Notice that both uplink*/
	/* and downlink tunnels will be affected.			*/
	umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_TUNNEL_NON_STANDBY, ue_addr, qos_type, IPC_ADDR_INVALID, UMTSC_GTP_NOT_USED, UmtsC_Downlink);
	umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_TUNNEL_NON_STANDBY, ue_addr, qos_type, IPC_ADDR_INVALID, UMTSC_GTP_NOT_USED, UmtsC_Uplink);

	FOUT;
	}

static void
umts_sgsn_gtp_command_send (int gtp_msg, IpT_Address ue_addr, int qos_type, IpT_Address end_point_address, int status, UmtsT_Comm_Direction comm_dir)
	{
	/** This function allow the SGSN process to send	**/
	/** commands to GTP module in order to perform		**/
	/** GTP tunneling operations. Here we call an	  	**/
	/** external funtion that is use for interfacing 	**/
	/** with the GTP module, we just provide a 			**/
	/** parameter that is going to be common for all 	**/
	/** calls of this function: the GTP module id.		**/

	FIN(umts_sgsn_gtp_command_send (int gtp_msg, IpT_Address ue_addr, int qos_type, IpT_Address end_point_address, int status, UmtsT_Comm_Direction comm_dir));
	
	/* Send the command message to GTP and provide the 	*/
	/* module id of the GTP layer.						*/
	umts_gtp_support_command_send (gtp_msg, ue_addr, qos_type,  end_point_address, status, comm_dir, UMTSC_GTP_NOT_USED, gtp_layer_objid);

	FOUT;
	}

static void 
umts_sgsn_gtp_command_process (unsigned int ue_addr, int qos_type)
	{
	UmtsT_Cn_Ue_Profile*	ue_profile_ptr;
	UmtsT_Cn_Pdp_Profile*	pdp_profile_ptr;
	int						attached_ue_id;
	int 					ptmsi;
	char					str1 [256], str2 [256];

	/** Process a command comming form the GPT module via remote		**/
	/** interrupt.														**/
	FIN (umts_sgsn_gtp_command_process (unsigned int ue_addr, int qos_type));
	
	/* Obtain the PTMSI address of the UE from its IP address.			*/	
	ptmsi = umts_cn_ptmsi_from_ip_addr_obtain (ue_addr);			

	/* Identify the UE that sent us the PDP context activation request.				*/
	attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
	ue_profile_ptr = ue_profile [attached_ue_id];
	pdp_profile_ptr = &(ue_profile_ptr->pdp_profile [qos_type]);

	/* If PDP Context already setup. RAB not setup yet. Check if		*/
	/* RAB ASSGT REQUEST message have already been sent to UTRAN by 	*/
	/* checking if TRABAssgt valid or not. If timer	TRABAssgt valid,    */
	/* wait until expiry of timer before sending RAB ASSIGNMENT REQUEST */
	/* again to UTRAN.													*/
	if (!op_ev_valid (pdp_profile_ptr->trab_assgt_evh))
		{
		/* Resend the RAB ASSIGNMENT REQUEST message any number of time	*/
		/* if there is still packets in the buffer.						*/
		/* This is an ltrace debug statement.                           */
		if (ltrace_active)
			{
			sprintf (str1, "SGSN: PDP context already setup; send RAB Assignment Request to UTRAN");
			sprintf (str2, "to setup RAB for UE%d.", ptmsi);
			op_prg_odb_print_minor (str1, str2, OPC_NIL);
	
			}

		/* Send RAB ASSIGNMENT REQUEST to UTRAN serving to UE.			*/
		umts_cn_rab_assgt_req_send (ptmsi, qos_type, op_sim_time (), OPC_FALSE);

		/* Reset the retry counter. At expiry of timer Trabasgt, the RAB ASSIGNMENT	*/
		/* REQUEST will be resent until the queue is empty. If the queue is empty,	*/
		/* it will retry sending the RAB ASSIGNMENT REQUEST until the maximum 		*/
		/* allowable number of retry.												*/
		ue_profile [attached_ue_id]->pdp_profile[qos_type].retry_count = 0;
		}
	
	FOUT;
	}

static void 
umts_sgsn_tos_to_qos_discovery (void)
	{
	List*						discovered_proc_record_lptr = OPC_NIL;
	OmsT_Pr_Handle				proc_record_hdl;
	int							list_size;
	double						max_pdp_tunnels_dbl;

	/** This function discovers the correponding GSN complement		**/
	/** nodes to the current GSN node. For SGSN nodes it will 		**/
	/** discover the corresponding GGSNs and viceversa. Signaling 	**/
	/** GTP tunnels will be established between GGSN-SGSN pairs 	**/
	/** that belongs to the same core network. Also for SGSN nodes	**/
	/** a list of available GGSNs will be created.					**/
	FIN (umts_sgsn_tos_to_qos_discovery (void));
	
	/* Discovered the process model who registered 			 		*/
	/* itself with "umts_protocol = node-b".						*/
	discovered_proc_record_lptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
		"protocol",			OMSC_PR_STRING,		"gtp",
		"gtp_node_type",	OMSC_PR_NUMBER,		(double) UmtsC_Gtp_Ggsn,
		"gsn_id",			OMSC_PR_NUMBER,		(double) gsn_id,		
		OPC_NIL);
	
	/* Get the number  of GSN nodes that belongs to the same core 	*/
	/* network. This list only contain the corresponding pair nodes	*/
	/* (i.e. if this a SGSN node then the list contains the 		*/
	/* available GGSNs, and viceversa).								*/
	list_size = op_prg_list_size (discovered_proc_record_lptr);

	if (list_size > 0)
		{
		/* Retrieve the process record.								*/
		proc_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
		
		/* Get the GGSN GTP process id, this is needed to 			*/
		/* comunicate eith that process.							*/
		oms_pr_attr_get (proc_record_hdl, "process handle",	OMSC_PR_PROHANDLE,	&ggsn_gtp_proc_handle);
		oms_pr_attr_get (proc_record_hdl, "active_tunnels",	OMSC_PR_POINTER,	&pdp_tunnels_count);
		oms_pr_attr_get (proc_record_hdl, "max_tunnels",	OMSC_PR_NUMBER,		&max_pdp_tunnels_dbl);
		max_pdp_tunnels = (int) max_pdp_tunnels_dbl;
		}
	
	/* Deallocate no longer needed process registry information.	*/
	while (list_size > 0)
		{
		op_prg_list_remove (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
		--list_size;
		}
	/* Free the memory allocated by the temporary list.				*/
	op_prg_mem_free (discovered_proc_record_lptr);

	FOUT;
	}

static IpT_Address
umts_sgsn_virtual_template_ip_addr_get (void)
	{
	
	/** This function obtains the virtual template interface address that	**/
	/** corresponds to the GSN services. 									**/
	FIN (umts_sgsn_virtual_template_ip_addr_get (void));

	/* The IP loopback interface address will be used as the virtual 		*/
	/* template interface address. Return the appropriate IP address.		*/
	FRET ((IpT_Address) ip_loopback_address_from_node_id (node_id));
	}

static void 
umts_sgsn_gtp_discovery (void)
	{
	List*						discovered_proc_record_lptr = OPC_NIL;
	OmsT_Pr_Handle				proc_record_hdl;
	int							list_size;
	double						gsn_id_dbl;

	/** This function discovers the correponding GSN ID used by the **/
	/** GTP module located in this node.							**/
	FIN (umts_sgsn_gtp_discovery (void));
	
	/* Discovered the module inside the current node who registered	*/
	/* itself with "gtp" protocol.									*/
	discovered_proc_record_lptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
		"node objid",		OMSC_PR_OBJID,		node_id,		
		"protocol",			OMSC_PR_STRING,		"gtp",
		OPC_NIL);
	
	/* Get the number of GTP modules that belongs to this node. Just*/
	/* one module is expected.										*/
	list_size = op_prg_list_size (discovered_proc_record_lptr);

	if (list_size > 0)
		{
		/* Retrieve the process record.								*/
		proc_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
		
		/* GSN ID from the GTP module in this node.			 		*/
		oms_pr_attr_get (proc_record_hdl, "gsn_id", OMSC_PR_NUMBER, &gsn_id_dbl);
		gsn_id = (int) gsn_id_dbl;
		}
	
	/* Deallocate no longer needed process registry information.	*/
	while (list_size > 0)
		{
		op_prg_list_remove (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
		--list_size;
		}
	/* Free the memory allocated by the temporary list.				*/
	op_prg_mem_free (discovered_proc_record_lptr);

	FOUT;
	}

static void
umts_cn_set_cnid_in_connected_rncs (void)
	{
	List*			discovered_rnc_procs_lptr		= OPC_NIL;
	List*			cn_list 						= OPC_NIL;
    int				num_connected_nodes				= OPC_INT_INVALID;
	int				ctr								= OPC_INT_INVALID;
	Objid			connected_node_objid			= OPC_OBJID_INVALID;
	Compcode		return_code						= OPC_COMPCODE_FAILURE;
	char			temp_str[128];
	OmsT_Pr_Handle	rnc_proc_record_hdl;
	
	/** When directional antennas and received power is used to do the		**/
	/** initial UE cell selection, it is important to make sure that the	**/
	/** UE's CN ID matches the CN ID of the Node B that it is assigned to.	**/
	/** (This cell selection is done in function 							**/
	/** umts_node_b_signaling_trchnls_configure ()). The CN ID is stored in	**/
	/** the SGSN. The process that we use to inform	the Node Bs of their CN	**/
	/** IDs is to let the SGSN set an attribute	named CN ID in the process 	**/
	/** registry of the RNCs that it is connected to. The Node B, can then	**/
	/** retrieve this CN ID from the process registry of the RNC that it is	**/
	/** connected to. Thus, once the Node B	knows its CN ID, this value can	**/
	/** be compared as well, when UEs are assigned to Node Bs in the above	**/
	/** mentioned function. The CN IDs must	match between UEs and Node Bs	**/
	/** because UEs must be in the same domain as their core network to 	**/
	/** enable GPRS services.												**/
	FIN (umts_cn_set_cnid_in_connected_rncs (void));
	
	/* We find out the Node IDs of all the nodes connected to this SGSN and	*/
	/* discover all RNC processes with the same Node ID. We set the 		*/
	/* attribute "cn id" in the process registry of all the RNC processes	*/
	/* that we discover are connected to this SGSN.							*/
	num_connected_nodes = op_topo_assoc_count (node_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX);

	/* Loop through all connected nodes.									*/
	for (ctr = 0; ctr < num_connected_nodes; ctr++)
		{
		/* Get the Node ID of the connected node and find out if it is an	*/
		/* RNC by looking up the process registry.							*/
		connected_node_objid = op_topo_assoc (node_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, ctr);
		
		/* Discover if this node is an RNC or not by trying to discover		*/
		/* RNC processes with this Node ID.									*/
		discovered_rnc_procs_lptr = op_prg_list_create ();
		return_code = oms_pr_process_discover (OPC_OBJID_INVALID, discovered_rnc_procs_lptr,
						"umts_protocol",	OMSC_PR_STRING,		"rnc",
						"node objid",		OMSC_PR_OBJID,		connected_node_objid,
						OPC_NIL);
		
		if (return_code == OPC_COMPCODE_FAILURE)
			{
			/* This node is not an RNC, therefore we free the memory and 	*/
			/* move on.														*/
			op_prg_mem_free (discovered_rnc_procs_lptr);
			continue;
			}
		else
			{
			/* Check to make sure that only 1 RNC process was discovered.	*/
			if (op_prg_list_size (discovered_rnc_procs_lptr) > 1)
				{
				/* More than one RNC process has the same Node ID. This is 	*/
				/* an error.												*/
				sprintf (temp_str, "Node Object ID %d has more than 1 RNC process running.", connected_node_objid);
				umts_cn_sim_end (temp_str, "", "");
				}
			
			/* The node is an RNC.											*/
			/* Set the CN ID in the process registry of this RNC.			*/
			rnc_proc_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_rnc_procs_lptr, OPC_LISTPOS_HEAD);
			
			/* Obtain the core network list of this RNC.					*/
			oms_pr_attr_get (rnc_proc_record_hdl, "cn id", OMSC_PR_POINTER, &cn_list, OPC_NIL);

			/* Append core net value to the list.							*/
			op_prg_list_insert (cn_list, &my_cn_id, OPC_LISTPOS_TAIL);
			}

		/* Free the memory													*/
		op_prg_mem_free (discovered_rnc_procs_lptr);
		}
	
	FOUT;
	}

static void
umts_cn_req_stat_record (UmtsT_Cn_Pdp_Profile *	pdp_profile_ptr, int qos, 
	UmtsT_Rrc_Rab_Type rab_resp_type, UmtsT_Ranap_Cause_Value cause)
	{
	double percent = 0.0;
	
	/** This function updates the stats whenever a response for a RAB 		**/
	/** request is received.												**/
	FIN (umts_cn_req_stat_record (pdp_profile_ptr, qos, rab_resp_type, cause));
	
	if (rab_resp_type == UmtsC_Rab_Setup)
		{
		/* Decide if the RAB is negotiated.									*/		
		if (cause == UmtsC_Max_Bitrate_Not_Available)
			{
			/* The RAB is accepted with negotiated looser QoS, record the 	*/
			/* stats.														*/
			op_stat_write (nb_req_negotiated[qos], 1.0);
			op_stat_write (tot_nb_req_negotiated, 1.0);		
			}
		
		op_stat_write (nb_req_granted[qos], 1.0);
		op_stat_write (tot_nb_req_granted, 1.0);
		
		/* Increase # of req granted.										*/
		count_curr_rab_req[qos]++;
		count_tot_curr_rab_req++;
		}
	
	else if (rab_resp_type == UmtsC_Rab_Released)
		{
		op_stat_write (nb_req_released[qos], 1.0);
		op_stat_write (tot_nb_req_released, 1.0);

		/* Decrease # of req granted.										*/
		count_curr_rab_req[qos]--;
		count_tot_curr_rab_req--;		
		}
	
	else if (rab_resp_type == UmtsC_Rab_Queued)
		{
		op_stat_write (nb_req_queued[qos], 1.0);
		op_stat_write (tot_nb_req_queued, 1.0);
		}
	
	else if (rab_resp_type == UmtsC_Rab_Modified)
		{
		/* The RAB is renegotiated.											*/
		op_stat_write (nb_req_renegotiated[qos], 1.0);		
		op_stat_write (tot_nb_req_renegotiated, 1.0);
		
		/* Update the percent of the current RAB renegotiated over total # 	*/
		/* of current RAB requests.											*/

		/* Compoute the percent per QoS.									*/
		if (count_curr_rab_req [qos] > 0)
			{
			percent	= 100.0 * 1.0 / count_curr_rab_req [qos];
			op_stat_write (pf_curr_req_renegotiated_qos [qos], percent);
			}
		
		/* Compute the total percent.										*/
		if (count_tot_curr_rab_req > 0)
			{
			percent = 100.0 * 1.0 / count_tot_curr_rab_req;
			op_stat_write (pf_curr_req_renegotiated, percent);
			}		
		}
	
	else if (rab_resp_type == UmtsC_Rab_Failed_Setup || rab_resp_type == UmtsC_Rab_Failed_Modified)
		{
		op_stat_write (nb_req_rejected[qos], 1.0);		
		op_stat_write (tot_nb_req_rejected, 1.0);
		}
	
	FOUT;
	}

static void
umts_cn_req_pdp_act_pk_delete (UmtsT_Cn_Pdp_Profile* pdp_profile_ptr)
	{
	/** This function will check if a request_pdp_activation packet **/
	/** exist and it will destroy it with is associated Ici.		**/	
	FIN (umts_cn_req_pdp_act_pk_delete (UmtsT_Cn_Pdp_Profile* pdp_profile_ptr));
	
	/* Check if the retransmission copy exists.						*/
	if (pdp_profile_ptr->req_pdp_act_pkptr != OPC_NIL)	
		{
		/* Destroy the copy of the packet that is kept in case of 	*/
		/* retransmission. 											*/
		umts_support_packet_and_ici_destroy (pdp_profile_ptr->req_pdp_act_pkptr);
		pdp_profile_ptr->req_pdp_act_pkptr = OPC_NIL;
		}
	
	FOUT;
	}

static void
umts_cn_rabassgt_response_out_of_time_log_write (void)
	{

	/** This funciton will write a simulation log message that		**/
	/** informs the user that a RAB assigment response has arrived	**/
	/** to the SGSN when its Trabassgt timer has already expired.	**/
	FIN (umts_cn_rabassgt_response_out_of_time_log_write ());

	/* Write an entry to the simulation log.						*/
	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                               \n"
		"  1. The CN %s is receiving a RAB         \n"
		"  assigment request for which its timer   \n"
		"  Trabassgt has already expired.          \n"
		"                                          \n"
		"CAUSE(S):                                 \n"
		"  1. The timer Trabassgt may not have a   \n"
		"  value sufficiently larger than that of  \n"
		"  timer Tqueuing.                         \n"
		"                                          \n"
		"SUGGESTION(S):                            \n"
		"  1. Choose a smaller Tqueuing or larger  \n"
		"  Trabassgt value.                        \n",
		my_name);

	FOUT;
	}

static void
umts_cn_invalid_ip_and_non_ip_nodes_in_netwrok_log_write (void)
	{

	/** This funciton will write a simulation log message that		**/
	/** informs the user that an invalid mix of non-IP and IP nodes	**/
	/** exists in the network.										**/
	FIN (umts_cn_invalid_ip_and_non_ip_nodes_in_netwrok_log_write ());

	/* Check if and IP module is present in the current SGSN node.	*/
	if (ip_module)
		{
		/* Handle the case: IP-SGSN and nonIP-UE.					*/
		
		/* Write an entry to the simulation log.                   	*/
		op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):\n"
		"  The SGSN node (%s) with IP support is   \n"
		"  receiving an ATTACH request from a UE   \n"
		"  node that does not support IP.          \n"
		"                                          \n"			
		"CAUSE(S):                                 \n"
 		"  There is at least one UE in the current \n"
		"  scenario that has no IP support         \n"
		"  (umts_station). Notice that IP and non-IP\n"
		"  node models cannot be used together in  \n"
		"  the same scenario.                      \n"
		"                                          \n"			
		"SUGGESTION(S):                            \n"
		"  Replace all UEs with no IP support      \n"
		" (umts_station) in the current network    \n"
		" scenario by UEs with IP support          \n"
		" (umts_wkstn).		                       \n",
		my_name);
		}
	else
		{
		/* Handle the case: nonIP-SGSN and IP-UE.					*/
		
		/* Write an entry to the simulation log.                   	*/
		op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):\n"
		"  The SGSN node (%s) with no IP support   \n"
		"  is receiving an ATTACH request from a UE\n"
		"  node that supports IP.                  \n"
		"                                          \n"			
		"CAUSE(S):                                 \n"
 		"  There is at least one UE in the current \n"
		"  scenario that has IP support            \n"
		"  (umts_wkstn). Notice that IP and non-IP \n"
		"  node models cannot be used together in  \n"
		"  the same scenario.                      \n"
		"                                          \n"			
		"SUGGESTION(S):                            \n"
		"  Replace all UEs with IP support         \n"
		" (umts_wkstn) in the current network      \n"
		" scenario by UEs with no IP support       \n"
		" (umts_station).			               \n",
		my_name);
		}

	FOUT;
	}

static void
umts_cn_ue_attached_list_dump (void)
	{
	int		i;
	
	/** This function will dump the contents of the currently attached IMSI, or PTMSI    **/
	/** (the same for all practical purposes for this model) to standard output with the **/
	/** UTRAN id of the UTRAN on which it currenlty camps.                               **/
	FIN (umts_cn_ue_attached_list_dump ());

	printf ("-------------------------\n");
	printf ("CURRENTLY CAMPING UE LIST\n");
	printf ("-------------------------\n");
	
	if (attached_ue_count == 0)
		{
		printf ("No UE is attached yet\n");
		FOUT;
		}

	for (i = 0; i < attached_ue_count; i++)
		printf ("UE with P-TMSI %d is attached to this CN node via stream %d.\n",
			ue_profile [i]->imsi , ue_profile [i]->strm_index);

	FOUT;
	}

static void
umts_cn_sim_end (const char* msg1, const char* msg2, const char* msg3)
	{
	
	/** Terminates the simulation with an error message.					**/
	FIN (umts_cn_sim_end (msg1, msg2, msg3));

	op_sim_end ("Error in SGSN process model:", msg1, msg2, msg3);

	FOUT;
	}

static void
umts_sgsn_hlr_table_print (PrgT_String_Hash_Table	*hlr_hash_table)
    {
    List*               keys_lptr;
	UmtsT_Hlr_Record*	hlr_record;
    int                 key_idx, total_keys;
    char*               key_str;
	char				ip_addr1[256], ip_addr2[256];

	/** This function displais the contents of the HLR table. 	**/
    FIN (umts_sgsn_hlr_table_print (PrgT_String_Hash_Table	*hlr_hash_table));

	/* Get a list to all the hash table keys.					*/
	keys_lptr = op_prg_list_create ();
    keys_lptr = prg_string_hash_table_keys_get (hlr_hash_table);

	/* Get the number of entries in the hash table.				*/
    total_keys = op_prg_list_size (keys_lptr);

	/* Check if there are entries.								*/
    if (total_keys == 0)
		{
		/* Cero entries found.									*/
		printf ("SGSN: <Home Locator Register is empty !>\n\n");
		}
	else
		{
		/* At least one entry in the HLR. Print the a header 	*/
		/* to start displaying the table.						*/
		printf ("Home Locator Register table\n");
		printf ("___________________________________________\n");
		printf ("|     UE IP addr     |    SGSN IP addr    |\n"); 
		printf ("___________________________________________\n"); 
		
		/* Go through all elements of the table.				*/
		for (key_idx = 0; key_idx < total_keys; key_idx++)
			{
			/* Get the current hash key.						*/
			key_str = (char *) op_prg_list_access (keys_lptr, key_idx);
			
			/* Get the current entry.							*/	
			hlr_record = (UmtsT_Hlr_Record *) prg_string_hash_table_item_get (hlr_hash_table, key_str);

			/* Convert the IP addresses to a readable format.	*/	
			ip_address_print (ip_addr1, hlr_record->ue_ip_address);
			ip_address_print (ip_addr2, hlr_record->sgsn_ip_address);
			
			/* Print entry contents.							*/	
			printf ("| %18s | %18s |\n", ip_addr1, ip_addr2);
			}
		printf ("___________________________________________\n"); 
		}

    FOUT;
    }

static void
umts_sgsn_mod_pdp_req_copy_destroy (UmtsT_Cn_Pdp_Profile* pdp_profile_ptr)
	{
	/** This function destroys the copy of PDP Context Modificaiton Request **/
	/** Message kept in the given PDP record for retransmissions together 	**/
	/** with its ICI and resets the retry count.							**/
	FIN (umts_sgsn_mod_pdp_req_copy_destroy (pdp_profile_ptr));
	
	/* If the RAB Assignemt Request packet is valid, destroy it.			*/
	if (pdp_profile_ptr->mod_pdp_req_pkptr != OPC_NIL)
		{
		/* Destroy the copy packet together with its ICI.					*/
		umts_support_packet_and_ici_destroy (pdp_profile_ptr->mod_pdp_req_pkptr);
		pdp_profile_ptr->mod_pdp_req_pkptr = OPC_NIL;
		}
						
	/* Reset retry counter to 0 on successfull modificaiton indicated in 	*/
	/* the PDP context modification accept message.							*/
	pdp_profile_ptr->mod_pdp_retry_count = 0;

	FOUT;
	}

static void
umts_cn_pdp_mod_req_send (int ptmsi, int qos, UmtsT_Qos_Negotiation_Profile * qos_neg_profile_ptr, double current_time)
	{
	Packet*					pkptr;
	Ici*					pdu_iciptr;
	UmtsT_Cn_Ue_Profile*	ue_profile_ptr;
	UmtsT_Cn_Pdp_Profile*	pdp_profile_ptr;
	char					str1[256];
	int						imsi_index;
	
	/** This function formats and sends the MODIFY PDP CONTEXT REQUEST		**/
	/** message to the UE. The packet will use the same format as ACTIVATE	**/
	/** PDP CONTEXT REQUEST message.										*/
	FIN (umts_cn_pdp_mod_req_send (ptmsi, qos, current_time));

	/* Determine the internal ID of the UE using its P-TMSI, and retrieve 	*/
	/* its record.															*/
	imsi_index = oms_aa_address_find (imsi_addr_pool_hdl, ptmsi);
	ue_profile_ptr  = ue_profile [attached_ue_index_array [imsi_index]];
	pdp_profile_ptr = &(ue_profile_ptr->pdp_profile [qos]);
	
	/* Remember the negotiated QoS before negotaiting with MS.				*/
	pdp_profile_ptr->qos_neg = *qos_neg_profile_ptr;
			
	/* Send a MODIFY PDP CONTEXT REQUEST message to MS.						*/
	/* Create the request message and its ICI.								*/
	pkptr = op_pk_create_fmt ("umts_gsm_activate_pdp_req");
	op_pk_nfd_set (pkptr, "message_id", UmtsC_Gsm_Modify_PDP_Request_To_UE);
	op_pk_nfd_set (pkptr, "pro_dis",   UmtsC_GSM);

	/* Set the RAB parameters using what's received from UTRAN				*/			
	op_pk_nfd_set (pkptr, "requested_QoS", qos_neg_profile_ptr, op_prg_mem_copy_create, op_prg_mem_free, sizeof (UmtsT_Qos_Negotiation_Profile));	
			
	/* For simulation purposes.                                             */
	pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
	op_ici_attr_set (pdu_iciptr, "src_imsi",  ptmsi);
	op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
	op_ici_attr_set (pdu_iciptr, "qos", qos);

	/* Associate the ICI with the packet.									*/
	op_pk_ici_set (pkptr, pdu_iciptr);
		
	/* Keep a copy of the packet in the PDP record for retransmissions.		*/
	if (pdp_profile_ptr->mod_pdp_req_pkptr != OPC_NIL)
		umts_support_packet_and_ici_destroy (pdp_profile_ptr->mod_pdp_req_pkptr);
	pdp_profile_ptr->mod_pdp_req_pkptr = umts_sgsn_packet_and_ici_copy (pkptr);
	pdp_profile_ptr->mod_pdp_retry_count = 0;

	/* Sends packet to the UTRAN.											*/
	umts_cn_sig_msg_queue (pkptr, ue_profile_ptr, qos);

	/* Record the time when the request is sent to MS.						*/
	pdp_profile_ptr->mod_pdp_req_time = current_time;
			
	/* Start timer T3386.													*/
	ue_profile_ptr->pdp_profile [qos].t3386_evh = op_intrpt_schedule_self (current_time + t3386, 
							UmtsC_Cn_T3386 + ue_profile_ptr->attached_ue_id + (qos << MASK_ID_BITS));

	/* Print a debug statement if enabled.									*/
	if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
		{
		sprintf (str1, "SGSN: Just sent MODIFY PDP CONTEXT REQUEST to UTRAN (UE%d, t=%f).", 
			ptmsi, current_time);
		op_prg_odb_print_minor (str1, OPC_NIL);
		}
			
	FOUT;
	}

static void
umts_cn_modify_nonexisting_pdp_log_write (void)
	{

	/** This funciton will write a simulation log message that informs the 	**/
	/* user that a RAB modification request has arrived	to the SGSN but the **/
	/* corresponding PDP profile doesn't exist. 							**/
	FIN (umts_cn_modify_nonexisting_pdp_log_write ());

	/* Write an entry to the simulation log.								*/
	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                               \n"
		"  1. The CN %s is receiving a RAB         \n"
		"  modificaiton request whose PDP profile  \n"
		"  doesn't exist.				           \n"
		"                                          \n"
		"CAUSE(S):                                 \n"
		"  1. The RNC requests a RAB modiciation   \n"
		"	  that has been released.			   \n",
		my_name);

	FOUT;
	}

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void umts_sgsn (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_umts_sgsn_init (int * init_block_ptr);
	void _op_umts_sgsn_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_umts_sgsn_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_umts_sgsn_alloc (VosT_Obtype, int);
	void _op_umts_sgsn_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
umts_sgsn (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (umts_sgsn ());

		{
		/* Temporary Variables */
		Packet*					pkptr;
		Packet*					s_pkptr;
		Packet*					copy_pkptr;
		Packet*					pdu_pkptr;
		int						cn_count;
		double					cn_id;
		double*					cn_ids_array;
		char					proc_model_name [128];
		char					dist_str [128];
		int						mt = -1;
		int						gtp_msg = -1;
		int						type, strm, code;
		int						attached_ue_id;
		int						subq_index;
		UmtsT_Cn_Ue_Profile*	ue_profile_ptr;
		UmtsT_Cn_Pdp_Profile*	pdp_profile_ptr;
		int						i, j;
		int            			imsi_index = -1;
		unsigned int			imsi, 
								ptmsi,
								dest_addr,
								pdp_addr,
								ip_addr,
								req_ptmsi,
								req_qos;
		int						fast_addr;
		UmtsT_Qos_Profile*		qos_profile_ptr;
		int						qos_type;
		int						rab_id; 
		UmtsT_Ranap_Cause_Value	cause;
		UmtsT_Gtp_Cause			gtp_cause;
		UmtsT_Rrc_Rab_Type		rab_type;
		int						num_pkts;
		double					time_stamp;
		int						nb_pkts;
		Ici*					pdu_iciptr = OPC_NIL;
		Ici*					ip_req_iciptr = OPC_NIL;
		double					transfer_delay;
		Boolean					forward_packet = OPC_TRUE;
		Objid					comp_attr_id;
		Objid					comp_attr_child_id;
		Objid					subq_id;
		IpT_Dgram_Fields*		ip_header_fields_ptr;
		double					current_time = 0.0;
		char					str1[256];
		char					str2[256];
		int						pkt_index_count;
		double					start_time;
		double					delay;
		Stathandle*				local_attach_delay_shdl_ptr;
		Stathandle*				global_attach_delay_shdl_ptr;
		OpT_Packet_Id			pkt_id;
		OpT_Packet_Id			tree_id;
		int						ip_tos;
		
		UmtsT_Service_Type_Value	serv_type;
		UmtsT_Packet_Information*	pk_info;
		
		UmtsT_Gtp_Pk_Fields*	gtp_header_fields_ptr;
		char					packet_name [128];
		Boolean					rab_assgt_req_send_f = OPC_FALSE;
		Ici*					gtp_iface_iciptr;
		Ici*					ici_ptr;
		IpT_Address				rem_addr;
		UmtsT_Gtp_Iface_Info*	ici_info_field_ptr;
		IpT_Address				ue_addr;
		InetT_Address*			inet_next_addr_ptr;
		UmtsT_Qos_Negotiation_Profile * tv_QoS_neg_profile_ptr;
		UmtsT_Qos_Negotiation_Profile * qos_neg_profile_ptr;
		Ici *					req_pk_iciptr = OPC_NIL;
		
		int						ue_index;
		int						tmp_imsi;
		UmtsT_Logical_Ch_Info*	logical_ch_info_ptr	= OPC_NIL;
		/* End of Temporary Variables */


		FSM_ENTER ("umts_sgsn")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "INIT", "umts_sgsn [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [INIT enter execs]", state0_enter_exec)
				{
				/* Get id information about various model entities.                        	*/
				self_id        = op_id_self      ();
				node_id        = op_topo_parent  (self_id);
				subnet_id      = op_topo_parent  (node_id);
				
				/* Pull some model attribute data into corresponding state variables.		*/
				op_ima_obj_attr_get (self_id, "CN ID",  &my_cn_id);
				op_ima_obj_attr_get (self_id, "Timers", &comp_attr_id);
				op_ima_obj_attr_get (self_id, "SGSN Behaviour", &sgsn_enable);
				comp_attr_child_id = op_topo_child (comp_attr_id, OPC_OBJTYPE_GENERIC, 0);
				op_ima_obj_attr_get (comp_attr_child_id, "T3350"     	  , &t3350     	);
				op_ima_obj_attr_get (comp_attr_child_id, "TRABAssgt"	  , &trab_assgt	);
				op_ima_obj_attr_get (comp_attr_child_id, "T3385"     	  , &t3385    	);
				op_ima_obj_attr_get (comp_attr_child_id, "T3386"     	  , &t3386    	);
				op_ima_obj_attr_get (comp_attr_child_id, "Processing Time", &proc_time	);
				op_ima_obj_attr_get (comp_attr_child_id, "Maximum Retry on Timer Expiry", &max_nb_retry_on_timer_expiry);
				op_ima_obj_attr_get (node_id, "name", my_name);
				
				/* Get a handle to the log file.                                            */
				log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, "UMTS", my_name, 1);
				
				/* Get the maximum number of IMSI this CN node can support, and determine   */
				/* the subqueue id of the special subqueues. The last subqueue (n-1) will	*/
				/* be used to buffer control message, and the n-2'th subqueue will be used	*/
				/* to buffer the data packets that are experiencing their network delay		*/
				/* (used only in CN nodes without IP and other higher layers).				*/
				op_ima_obj_attr_get (self_id, "subqueue", &subq_id);
				max_imsi_count = op_topo_child_count (subq_id, OPC_OBJMTYPE_ALL);
				
				/* Set the local tunnel count to zero.										*/
				pdp_tunnels_local_count = 0;
				
				/* Assign the special subqueue used to store the packets whose network		*/
				/* delay is modeled by this process model.									*/
				nt_delay_subq = max_imsi_count - 1;
				
				/* Determine the total number of UEs that can be supported (each UE needs	*/
				/* one subqueue for each QoS; i.e. 4 subqueues).							*/
				max_imsi_count = (max_imsi_count - 1) / UMTSC_NUM_QOS_CLASSES;
				
				/* Initialize the current IMSI count to 0.                                  */
				attached_ue_count = 0;
				
				/* Reset all flags.											               	*/
				pdp_context_f = OPC_FALSE;
				rab_setup_f   = OPC_FALSE;
				ms_status     = -1;
				
				/* Set the flag that indicates whether the simulation is running in debug	*/
				/* mode.																	*/
				debug_mode = op_sim_debug (); 
				
				/* Initialize statistics.													*/
				umts_cn_statistics_init ();
				
				/* Load the network delay distribution that will be used for only non-IP	*/
				/* data packets to model their Internet delay between the source and		*/
				/* destination UEs.													   		*/
				op_ima_obj_attr_get (self_id, "Network Delay", dist_str);
				nt_delay_dist_hdl = oms_dist_load_from_string (dist_str);
				
				/* Time to register this process in the model wide process registry.		*/
				op_ima_obj_attr_get (self_id, "process model", proc_model_name);
				process_record_hdl = (OmsT_Pr_Handle) oms_pr_process_register (node_id, self_id, op_pro_self (), proc_model_name);
				
				/* Advertise the attributes in the process registery that will be queried	*/
				/* by the neighbor modules.													*/
				oms_pr_attr_set (process_record_hdl,
					"node objid",			OMSC_PR_OBJID,			node_id,
					"protocol",				OMSC_PR_STRING,			"arp",
					"umts_protocol",		OMSC_PR_STRING,			"cn",
					"umts_node_type",		OMSC_PR_STRING,			"umts_with_ip",
					"core_node_type",		OMSC_PR_STRING,			"sgsn",
					"module id",   			OMSC_PR_OBJID,			self_id,
					"domain_id",			OMSC_PR_NUMBER,			(double) my_cn_id,
					"gsn_id",				OMSC_PR_NUMBER,			(double) gsn_id,
					"sgsn_enable",			OMSC_PR_NUMBER,			(double) sgsn_enable,
					OPC_NIL);
				
				/* Schedule a self interrupt to complete initialization.				   	*/
				op_intrpt_schedule_self (op_sim_time (), INIT_CODE);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"umts_sgsn")


			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "INIT", "umts_sgsn [INIT exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [INIT exit execs]", state0_exit_exec)
				{
				/* Unless it has been already done, determine the total number of	*/
				/* the UEs in the entire network and update the corresponding 		*/
				/* global avriable.													*/
				if (global_ue_count == 0)
					{
					/* Use process registry to find out the number of all UEs.		*/
					discovered_gmm_proc_record_lptr = op_prg_list_create ();
					oms_pr_process_discover (OPC_OBJID_INVALID, discovered_gmm_proc_record_lptr,
						"umts_protocol",		OMSC_PR_STRING,		"gmm",
						OPC_NIL);
				
					/* Size of the list is equal to the number of UEs in the		*/
					/* network.														*/
					global_ue_count = op_prg_list_size (discovered_gmm_proc_record_lptr);
					}
				
				/* In order to initialize the UE global information make sure that 	*/
				/* there are UEs in the network. Otherwise this initialization will	*/
				/* not take place.													*/
				if (global_ue_count > 0)
					{
					/* Create an array that will serve as a mapping from global 	*/
					/* index of an IMSI to the internal index of that UE for this 	*/
					/* SGSN module.													*/
					attached_ue_index_array = (int *) op_prg_mem_alloc (global_ue_count * sizeof (int));
					for (i = 0; i < global_ue_count; i++)
						attached_ue_index_array[i] = NOT_ATTACHED;
				
					/* Obtain a handle to the IMSI address pool. We can do this		*/
					/* using process record of any GMM.								*/
					process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_gmm_proc_record_lptr, OPC_LISTPOS_HEAD);
					oms_pr_attr_get (process_record_hdl, "auto address handle", OMSC_PR_POINTER, &imsi_addr_pool_hdl);
				
					/* Initialize the service counters.								*/
					count_service_request = (int **) op_prg_mem_alloc (global_ue_count * sizeof (int *));        	
					for (i = 0; i < global_ue_count; i++)
						{
						count_service_request [i] = (int *) op_prg_mem_alloc (UMTSC_NUM_QOS_CLASSES * sizeof (int));
						for (j = 0; j < UMTSC_NUM_QOS_CLASSES; j++)
							count_service_request[i][j] = 0;
						}
				
					/* Initialize the UE profile array. The memory for the profiles	*/
					/* is not going to be alloacted right now. We will do it only 	*/
					/* for the attached UEs, and when thay are attached.			*/
					ue_profile = (UmtsT_Cn_Ue_Profile **) op_prg_mem_alloc (global_ue_count * sizeof (UmtsT_Cn_Ue_Profile *));
					for (i = 0; i < global_ue_count; i++)
						ue_profile [i] = OPC_NIL;
					
					/* Initialize te RAB request counters.							*/
					for (i = 0; i< UMTSC_NUM_QOS_CLASSES; i++)
						count_curr_rab_req [i] 		 = 0;
					count_tot_curr_rab_req = 0;
					}
				
				/* Create a temporary list to be used in the process discoveries	*/
				/* below.															*/
				discovered_proc_records_lptr = op_prg_list_create ();
				
				/* Unless it has been already done, verify the uniqueness of the CN	*/
				/* IDs of the CN nodes in the network.								*/
				if (cn_ids_verified == OPC_FALSE)
					{
					/* Switch the flag to prevent repetition of the verification.	*/
					cn_ids_verified = OPC_TRUE;
					
					/* Discover the process records of all the SGSN modules in the	*/
					/* network.														*/
					oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_records_lptr,
						"umts_protocol",		OMSC_PR_STRING,		"cn",
						OPC_NIL);
					
					/* Obtain the number of CN nodes in the network.				*/
					cn_count = op_prg_list_size (discovered_proc_records_lptr);
					
					/* Create a temporary array to keep the track of the assigned	*/
					/* CN IDs.														*/
					cn_ids_array = (double *) op_prg_mem_alloc (cn_count * sizeof (double));
					
					/* Go over the list of CN nodes. Obtain their CN IDs and		*/
					/* verify their uniqueness.										*/
					for (i = 0; i < cn_count; i++)
						{
						/* Get the next record and its CN ID.						*/
						process_record_hdl = (OmsT_Pr_Handle) op_prg_list_remove (discovered_proc_records_lptr, OPC_LISTPOS_HEAD);
						oms_pr_attr_get (process_record_hdl, "domain_id", OMSC_PR_NUMBER, &cn_id);
						
						/* Make sure this CN ID is unique.							*/
						for (j = 0; j < i; j++)
							{
							if (cn_id == cn_ids_array [j])
								{
								/* We found a duplicate. Terminate the simulation.	*/
								sprintf (str1, "two CN nodes have their UMTS CN IDs set to \"%d\". These IDs, which are", (int) cn_id);
								umts_cn_sim_end ("The CN IDs of the CN (SGSN) nodes in the network are not unique. At least", str1,
									             "used for IP auto addressing, must be set uniquely throughout the network.");
								}
							}
						
						/* No duplicate found. Add the current ID to the list.		*/
						cn_ids_array [i] = cn_id;
						}
					
					/* Free the memory of the temporary array since we are done		*/
					/* with it.														*/
					op_prg_mem_free (cn_ids_array);
					}
									             					
				/* Check whether we are operating below an IP module.				*/
				oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_records_lptr,
					"node objid",	OMSC_PR_OBJID,		node_id,
					"protocol",		OMSC_PR_STRING,		"ip",
					OPC_NIL);
				
				/* There must be either zero or one IP module in the node (if there	*/
				/* were multiple, then ip_encap would terminate the simulation).	*/
				if (op_prg_list_size (discovered_proc_records_lptr) > 0)
					{
					/* Obtain the handle to fast IP address look-up table which we	*/
					/* will use for IP address to P-TMSI conversion in the downlink	*/
					/* direction.											   		*/
					fast_ip_addr_table_hdl = nato_table_handle_get ("ip_table");
				
					/* Access the process record of IP's parent process.			*/
					process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_records_lptr, OPC_LISTPOS_HEAD);
					
					/* Get the module objid of the IP layer.						*/
					oms_pr_attr_get (process_record_hdl, "module objid", OMSC_PR_OBJID, &ip_module_objid);
				
					if (sgsn_enable)
						{
						/* Indicate that this SGSN is running below IP.				*/
						ip_module = OPC_TRUE;	
						}
					else
						{
						ip_module = OPC_FALSE;	
						pdp_tunnels_count = (int *) op_prg_mem_alloc (sizeof(int));
						*pdp_tunnels_count = 0;
						max_pdp_tunnels = 10;
						}
				
					/* If it has not been created, create the home locator register	*/
					/* as a hash table. It will be use by the core network in order	*/
					/* to map every UE to its current SGSN.							*/
					if (hlr_dbase_hash_table == OPC_NIL && global_ue_count > 0)
						hlr_dbase_hash_table  = (PrgT_String_Hash_Table *) prg_string_hash_table_create (global_ue_count, IPC_ADDR_STR_LEN);
				
					/* Get GTP module information using the registry.				*/
					umts_sgsn_gtp_discovery ();
					}
				else
					{
					fast_ip_addr_table_hdl = OPC_NIL;
					ip_module = OPC_FALSE;
					}
				
				/* Register this SGSN's CN ID in the connected RNCs.				*/
				umts_cn_set_cnid_in_connected_rncs ();
							
				/* See if ODB has set a label trace for this module.                */
				if (op_prg_odb_ltrace_active ("umts")     || op_prg_odb_ltrace_active ("umts_cn") ||
					op_prg_odb_ltrace_active ("umts_sgsn"))
					ltrace_active = OPC_TRUE;
				else
					ltrace_active = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (10, state10_enter_exec, ;, "default", "", "INIT", "init_before_ip1", "tr_168", "umts_sgsn [INIT -> init_before_ip1 : default / ]")
				/*---------------------------------------------------------*/



			/** state (WAIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "WAIT", state1_enter_exec, "umts_sgsn [WAIT enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [WAIT enter execs]", state1_enter_exec)
				{
				ms_status     = -1;
				pdp_context_f = OPC_FALSE;
				rab_setup_f   = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"umts_sgsn")


			/** state (WAIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "WAIT", "umts_sgsn [WAIT exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [WAIT exit execs]", state1_exit_exec)
				{
				/* See if ODB has set a label trace for this module.                */
				if (debug_mode && (op_prg_odb_ltrace_active ("umts") || op_prg_odb_ltrace_active ("umts_cn") ||
					               op_prg_odb_ltrace_active ("umts_sgsn")))
					ltrace_active = OPC_TRUE;
				else
					ltrace_active = OPC_FALSE;
				
				/* Store the current time to be used during this invocation.		*/
				current_time = op_sim_time ();
				
				type = op_intrpt_type ();
				if (type == OPC_INTRPT_STRM)
					{
					/* Retrieve the packet and its associated ICI.					*/
					strm       = op_intrpt_strm ();
					pkptr      = op_pk_get (strm);
					pdu_iciptr = op_pk_ici_get (pkptr);
					
					/* If IP is supported then retrieve the Ici associated with the strm interrupt. */
					if (ip_module)
						{
						gtp_iface_iciptr = op_intrpt_ici ();
				
						/* Get the information from the interrupt's ici.			*/
						op_ici_attr_get (gtp_iface_iciptr, "information", &ici_info_field_ptr);
						rem_addr = ici_info_field_ptr->rem_addr;
						
						/* Free the memory used by the ici's field.					*/
						op_prg_mem_free (ici_info_field_ptr);
						
						/* Destroy the ici.											*/
						op_ici_destroy (gtp_iface_iciptr);
						}
				
					/* IP packets coming from higher layer do not contain any ICI.	*/
					/* Check for this condition.									*/
					if (pdu_iciptr == OPC_NIL)
						{
						/* All IP packets are treated as data packets.				*/
						mt = DATA;
						
						/* Check if this is a GTP message.							*/
						op_pk_format (pkptr, packet_name);
						if (strcmp (packet_name, "umts_gtp") == 0)
							{
							/* Get the GTP header.									*/
							op_pk_nfd_access (pkptr, "header", &gtp_header_fields_ptr);
				
							/* Copy the GTP message.								*/
							gtp_msg = gtp_header_fields_ptr->msg_type;
							
							/* Obtain the type of message received from GTP.		*/	
							if (gtp_msg == UmtsC_Gtp_Create_Pdp_Context_Response)
								mt = GTP_RESPONSE;
							else if (gtp_msg == UmtsC_Gtp_Pdu_Notification_Request)
									mt = GTP_REQUEST;
							}
						}
					else
						{
						/* Obtain message type information. It is in the header		*/
						/* for comtrol messages and in the ICI for data packets.	*/
						if (op_ici_attr_exists (pdu_iciptr, "message_type"))
							op_ici_attr_get (pdu_iciptr, "message_type", &mt);
						else
							op_pk_nfd_get (pkptr, "message_id", &mt);
						}
					}
				if (type == OPC_INTRPT_SELF)
					{
					code = op_intrpt_code ();
				
					if ((code & TIMER_MASK) == UmtsC_Cn_Hold_Timer)
						{
						/* First find for which queue the timer expired. The timer 	*/
						/* is valid for the first packet at head of queue. The		*/
						/* interrupt code contains sufficient information to		*/
						/* identify the queue.										*/
						attached_ue_id = code & UE_ID_MASK;
						qos_type       = (code & QOS_MASK) >> MASK_ID_BITS;
						subq_index     = attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type;
				
						/* Print an ltrace debug message in ODB if enabled.         */
						if (ltrace_active)
							{
							sprintf (str1, "Retry timer expried for UE of IMSI %d for QoS %d\n",
								ue_profile [attached_ue_id]->imsi, qos_type);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* Remove the packet at the head of the queue and discard	*/
						/* it.														*/
						pkptr = op_subq_pk_remove (subq_index, OPC_QPOS_HEAD);
				
						/* Do not destroy the Ici for a Signaling Packet.			*/
						if (qos_type != UMTSC_QOS_SIG_INDEX)
							{
							op_ici_destroy (op_pk_ici_get (pkptr));
							}
						op_pk_destroy (pkptr);
									 
						/* If these is any remaining packet on queue, set holding	*/
						/* timer for next packet on queue.							*/
						if (op_subq_empty (subq_index) == OPC_FALSE)
							{
							/* Then, set the holding timer for the next packet at	*/
							/* head of queue.										*/
							pkptr = op_subq_pk_access (subq_index, OPC_QPOS_HEAD);
							transfer_delay = ue_profile[attached_ue_id]->pdp_profile[qos_type].qos.transfer_delay / 1000.0;
									
							/* Start the holding timer for the oldest packet on		*/
							/* queue.												*/
							ue_profile[attached_ue_id]->pdp_profile[qos_type].hold_time_evh = 
								op_intrpt_schedule_self (op_q_insert_time (pkptr) + transfer_delay, code);
							}
						}
					}
				else if (type == OPC_INTRPT_REMOTE)
					{
					/* Get the ici that comes with the interrupt.					*/
					ici_ptr = op_intrpt_ici ();
					
					/* Obtain the ici fields that will be used to process the GTP	*/
					/* message.														*/
					op_ici_attr_get (ici_ptr, "address", 	&ue_addr);
					op_ici_attr_get (ici_ptr, "qos_type", 	&qos_type);
					op_ici_attr_get (ici_ptr, "msg", 		&mt);
					op_ici_attr_get (ici_ptr, "cause", 		&gtp_cause);	
				
					/* Destroy the ici.												*/
					op_ici_destroy (ici_ptr);
					
					/* If GTP is sending a request to RANAP to start a RAB then 	*/
					/* process it accordingly.										*/
					if (mt == UMTSC_GTP_CMD_RANAP_RAB_START)
						{
						umts_sgsn_gtp_command_process (ue_addr, qos_type);
						
						/* Make sure to reset the message value.					*/
						mt = -1;
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (WAIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_sgsn [WAIT trans conditions]", state1_trans_conds)
			FSM_INIT_COND (ATTACH)
			FSM_TEST_COND (PDP_REQ || T3385_EXP || GTP_RES)
			FSM_TEST_COND (DETACH)
			FSM_TEST_COND (RAB_RESP || RAB_REL || TRAB_ASSGT_EXP)
			FSM_TEST_COND (RAB_MODIFY || PDP_MODIFY || T3386_EXP)
			FSM_TEST_COND (SERVICE)
			FSM_TEST_COND (PKT_ARVL)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("WAIT")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "ATTACH", "", "WAIT", "ATTACH", "tr_97", "umts_sgsn [WAIT -> ATTACH : ATTACH / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "PDP_REQ || T3385_EXP || GTP_RES", "", "WAIT", "PDP ACTIVATE", "tr_106", "umts_sgsn [WAIT -> PDP ACTIVATE : PDP_REQ || T3385_EXP || GTP_RES / ]")
				FSM_CASE_TRANSIT (2, 8, state8_enter_exec, ;, "DETACH", "", "WAIT", "DETACH", "tr_122", "umts_sgsn [WAIT -> DETACH : DETACH / ]")
				FSM_CASE_TRANSIT (3, 4, state4_enter_exec, ;, "RAB_RESP || RAB_REL || TRAB_ASSGT_EXP", "", "WAIT", "RAB SETUP", "tr_132", "umts_sgsn [WAIT -> RAB SETUP : RAB_RESP || RAB_REL || TRAB_ASSGT_EXP / ]")
				FSM_CASE_TRANSIT (4, 7, state7_enter_exec, ;, "RAB_MODIFY || PDP_MODIFY || T3386_EXP", "", "WAIT", "PDP MODIFY", "tr_134", "umts_sgsn [WAIT -> PDP MODIFY : RAB_MODIFY || PDP_MODIFY || T3386_EXP / ]")
				FSM_CASE_TRANSIT (5, 5, state5_enter_exec, ;, "SERVICE", "", "WAIT", "SERVICE REQ", "tr_138", "umts_sgsn [WAIT -> SERVICE REQ : SERVICE / ]")
				FSM_CASE_TRANSIT (6, 6, state6_enter_exec, ;, "PKT_ARVL", "", "WAIT", "PAGING", "tr_146", "umts_sgsn [WAIT -> PAGING : PKT_ARVL / ]")
				FSM_CASE_TRANSIT (7, 1, state1_enter_exec, ;, "default", "", "WAIT", "WAIT", "tr_148", "umts_sgsn [WAIT -> WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (ATTACH) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "ATTACH", state2_enter_exec, "umts_sgsn [ATTACH enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [ATTACH enter execs]", state2_enter_exec)
				{
				if (type == OPC_INTRPT_STRM)
					{
					if (mt == UmtsC_Gmm_Attach_Request)
						{		
						/* On receipt of GPRS attach request, update UE context and set			*/
						/* attach_f in profile to TRUE. First determine the IMSI of the UE that	*/
						/* sent this attach request packet.										*/
						op_pk_nfd_get (pkptr, "IMSI", &imsi);
				
						if (op_prg_odb_ltrace_active ("umts_attach") || op_prg_odb_ltrace_active ("umts"))
							{
							pkt_id = op_pk_id (pkptr);
							tree_id = op_pk_tree_id (pkptr);
							sprintf (str1, "SGSN%d: received ATTACH REQUEST packet(" OPC_PACKET_ID_FMT ") of tree(" OPC_PACKET_ID_FMT ") from UE%d in ATTACH state.", node_id, pkt_id, tree_id, imsi);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* Obtain the index of UEs IMSI in the address pool, which we will use	*/
						/* in our UE routing table as reference.								*/
						imsi_index = oms_aa_address_find (imsi_addr_pool_hdl, imsi);
						
						/* Check for possible internal error case.								*/
						if (imsi_index < 0)
							op_sim_end ("Internal error:", "packet contains unknown IMSI.", "", "");
						
						/* Extract the IP (PDP) address of the UE from ICI and determine the	*/
						/* fast address for UEs IP address.										*/
						op_ici_attr_get (pdu_iciptr, "pdp_address", &ip_addr);
				
						/* If the IP address is set then the packet comes from a UE workstation	*/
						/* (UE with IP support).												*/
						if (ip_addr != UMTSC_UNSET_PDP_ADDR)
							{
							/* Packets comming from UEs with IP support must be received by a 	*/
							/* SGSN that also supports IP.										*/
							if (ip_module)
								{
								/* This packet comes from a UE that suports IP and it is 		*/
								/* received by a SGSN with IP support, continue with the 		*/
								/* packet processing.											*/
								
								/* Obtain the fast IP address index of the arriving IP address	*/
								/* from the nato table.											*/
								fast_addr = nato_table_address_to_index (fast_ip_addr_table_hdl, ip_addr, 0);
						
								/* Register the IMSI below the fast IP address as the minor address	*/
								/* for efficient P-TMSI look-up in downlink direction.				*/
								nato_table_lower_layer_address_register (fast_ip_addr_table_hdl, fast_addr, (OpT_Int64) imsi, PTMSI_ADDR_TYPE);
								}
							else
								{
								/* This SGSN does not support IP and a packet from a UE with IP	*/
								/* support has been received. IP and non-IP UMTS models cannot 	*/
								/* be mixed in the same network scenario. Stoping the 			*/
								/* simulation and writing a simulation log message.				*/
								umts_cn_invalid_ip_and_non_ip_nodes_in_netwrok_log_write ();				
								umts_cn_sim_end ("SGSN node with no IP support is receiving traffic from", 
												 "a UE with IP support (umts_wkstn). Simulation will stop.",
									      		 "Please check the simulation log for more details.");
								}
							}
						else
							{
							/* The PDP address (IP) is unset in the incomming ATTACH request, 	*/
							/* it means that the traffic is comming from a non-IP UE. Make sure	*/
							/* this is a non-IP SGSN to continue with the simulation. 			*/
							if (ip_module)
								{
								/* This SGSN does not support IP and a packet from a UE with IP	*/
								/* support has been received. IP and non-IP UMTS models cannot 	*/
								/* be mixed in the same network scenario. Stoping the 			*/
								/* simulation and writing a simulation log message.				*/
								umts_cn_invalid_ip_and_non_ip_nodes_in_netwrok_log_write ();
								umts_cn_sim_end ("SGSN with IP support is receiving traffic from",
									   			 "a UE with no IP support (umts_station). Simulation will stop.",
									      		 "Please check the simulation log for more details.");
								}
							}
						
						/* This is an ltrace debug statement.                                   */
						if (ltrace_active)
							{
							sprintf (str1, "SGSN: Just received ATTACH REQUEST from UE%d.", imsi);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* Check whether this is the first time we are receiving an ATTACH		*/
						/* REQUEST from this UE.												*/		
						if (attached_ue_index_array [imsi_index] == NOT_ATTACHED)
							{
							/* Initial ATTACH REQUEST from this UE. Assign an internal ID for	*/
							/* this UE and create its record.									*/
							attached_ue_id = attached_ue_count;
							ue_profile_ptr = umts_cn_ue_profile_create ();
							
							/* Store this UEs internal ID for future reference.					*/
							attached_ue_index_array [imsi_index] = attached_ue_id;
							
							/* Update MM context for this UE									*/
							ue_profile_ptr->imsi           = imsi;
							ue_profile_ptr->attached_ue_id = attached_ue_id;
							ue_profile_ptr->attach_f       = OPC_TRUE;      
							ue_profile [attached_ue_id]    = ue_profile_ptr;
							
							/* Increment the count for the number of UEs this CN currently		*/
							/* services.														*/
							umts_cn_ue_count_increment (imsi);
							}
						else
							/* Retransmission of ATTACH REQUEST. Obtain the internal UE ID.		*/
							attached_ue_id = attached_ue_index_array [imsi_index];
						
						/* Note the stream index from which we received the ATTACH REQUEST. We	*/
						/* will use this index to send packets to the UTRAN that is serving to	*/
						/* this UE.																*/
						ue_profile [attached_ue_id]->strm_index = strm;
				
						/* If this is a SGSN node with IP support, register the IP address of 	*/
						/* Serving RNC node that corresponds to the UE processing its 			*/
						/* attachement.															*/
						if (ip_module)
							{
							ue_profile [attached_ue_id]->srnc_ip_addr = rem_addr;
							}
						
						/* Extract the additional information from the request message.			*/
						op_pk_nfd_get (pkptr, "follow_on_req", &(ue_profile [attached_ue_id]->follow_on_req));
							
						/* Destroy the ATTACH REQUEST packet.									*/
						op_pk_destroy  (pkptr);
				
						/* Simply send ATTACH ACCEPT for now without performing any security	*/
						/* checks. Create the message and fill its fields.						*/
						pkptr = op_pk_create_fmt ("umts_gmm_attach_accept");
						op_pk_nfd_set (pkptr, "message_id",    UmtsC_Gmm_Attach_Accept);
						op_pk_nfd_set (pkptr, "pro_dis",       UmtsC_GMM);
						op_pk_nfd_set (pkptr, "attach_result", UmtsC_Gmm_GPRS_Attach);
						ptmsi = imsi;
						op_pk_nfd_set (pkptr, "PTMSI",         ptmsi);
						
						/* Create an ICI to accompany the packet.								*/
						pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
						op_ici_attr_set (pdu_iciptr, "src_imsi",  ptmsi);
						op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
						op_pk_ici_set (pkptr, pdu_iciptr);
						
						/* Keep a copy of the packet which we may need in case of a 			*/
						/* retransmission. Also increment the retry count.						*/
						ue_profile [attached_ue_id]->attach_accept_pkptr = op_pk_copy (pkptr);
						ue_profile [attached_ue_id]->retry_count++;
				
						/* Print an attach debug statement if engabled.                         */
						if (op_prg_odb_ltrace_active ("umts_attach") || op_prg_odb_ltrace_active ("umts"))
							{
							pkt_id = op_pk_id (pkptr);
							tree_id = op_pk_tree_id (pkptr);
							sprintf (str1, "SGSN%d: sending ATTACH ACCEPT packet(" OPC_PACKET_ID_FMT ") of tree(" OPC_PACKET_ID_FMT ") to UE%d in ATTACH state", node_id, pkt_id, tree_id, ptmsi);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* Send ACCEPT back via the UTRAN from which we recived the REQUEST.	*/
						umts_cn_pk_send_delayed (pkptr, ue_profile [attached_ue_id]);
				
						/* Schedule a self interrupt for T3350 expiration together with the		*/
						/* IMSI information. Only start timer T3350 when an ATTACH COMPLETE		*/
						/* message is expected from the UE.										*/
						ue_profile [attached_ue_id]->t3350_evh = 
							op_intrpt_schedule_self (current_time + t3350, UmtsC_Cn_T3350 + attached_ue_id);
						}
					else
						{
						/* We received an ATTACH COMPLETE packet from a UE.                     */
				
						/* Identify the UE that sent the ATTACH COMPLETE packet and retrieve its*/
						/* record.																*/
						op_ici_attr_get (pdu_iciptr, "src_imsi", &ptmsi);
						ue_profile_ptr = ue_profile [umts_cn_ue_id_get (ptmsi)];
				
						/* Print an attach debug statment if enabled.                           */
						if (op_prg_odb_ltrace_active ("umts_attach") || op_prg_odb_ltrace_active ("umts"))
							{
							pkt_id = op_pk_id (pkptr);
							tree_id = op_pk_tree_id (pkptr);
							sprintf (str1, "SGSN%d: received ATTACH COMPLETE packet(" OPC_PACKET_ID_FMT ") of tree(" OPC_PACKET_ID_FMT ") from UE%d", node_id, pkt_id, tree_id, ptmsi);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* Since the GPRS attachment for this UE is completed, update the GPRS		*/
						/* Attach statistics. The handles and attach initiation time information	*/
						/* was sent by UE with the message.											*/
						pkt_index_count = op_pk_fd_max_index (pkptr);
						op_pk_fd_get (pkptr, pkt_index_count - 2, &start_time);
						op_pk_fd_get (pkptr, pkt_index_count - 1, &local_attach_delay_shdl_ptr);
						op_pk_fd_get (pkptr, pkt_index_count,     &global_attach_delay_shdl_ptr);
						
						/* Update the statistics.													*/
						delay = current_time - start_time;
						op_stat_write (*local_attach_delay_shdl_ptr, delay);
						op_stat_write (*global_attach_delay_shdl_ptr, delay);
				
						/* If this SGSN node is supporting UE workstation models then an IP module 	*/
						/* exists. If that is the case register the UE's PDP address in the HLR.	*/
						if (ip_module)
							{
							/* Read the IP address of the UE.										*/
							op_ici_attr_get (pdu_iciptr, "pdp_address", &ip_addr);
							
							/* Register the UE IP address in the Home Locator Register together 	*/
							/* with the corresponding SGSN interface address.						*/
							umts_sgsn_hlr_ue_registration (ip_addr, sgsn_iface_ip_addr);
							}
						
						/* Destroy the received packet and its ICI.									*/
						op_ici_destroy (pdu_iciptr);
						op_pk_destroy (pkptr);
				
						/* Stop timer T3350 for this UE.										    */
						if (op_ev_valid (ue_profile_ptr->t3350_evh))   
							op_ev_cancel (ue_profile_ptr->t3350_evh);
					
						/* Since the "attach" process is complete, we can destroy the copy of the   */
						/* accept packet and its ICI, and reset the retry count.					*/
						op_ici_destroy (op_pk_ici_get (ue_profile_ptr->attach_accept_pkptr));
						op_pk_destroy (ue_profile_ptr->attach_accept_pkptr);
						ue_profile_ptr->attach_accept_pkptr = OPC_NIL;
						ue_profile_ptr->retry_count         = 0;
				
						/* Update MM context for this UE by setting the status of the MS to 		*/
						/* connected.																*/
						ue_profile_ptr->ms_status_f = CONNECTED;
				
						/* Print a debug statement if enabled.										*/
						if (ltrace_active)
							{
							sprintf (str1, "SGSN: Just received ATTACH COMPLETE from UE%d.", ptmsi);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* If follow-on request was set to YES in ATTACH REQUEST, keep RRC			*/
						/* connection. Otherwise, release Iu and RRC connections (PS signaling		*/
						/* connection).																*/
						if (ue_profile_ptr->follow_on_req == OPC_FALSE)
							{
							op_sim_end ("SGSN: (TBC) Need to release Iu and RRC connection. Once done, reset UE_status_f=FALSE", "Not supported in Release-1", "", "");
							}
						}
					}
				else
					{
					/* Otherwise, we received a self interrupt indicating the expiration of a T3350	*/
					/* timer. First determine which UE is associated with this timer, and then		*/
					/* retransmit the attach packet to that UE if the number of retry is smaller	*/
					/* than max_nb_retry_on_timer_expiry. (We received 'OPC_INTRPT_SELF').   		*/
				
					/* Determine which UE's "ATTACH COMPLETE" message did not arrive on time        */
					/* causing its T3350 to expire, and retrieve its record.						*/
					attached_ue_id = code & UE_ID_MASK;
					ue_profile_ptr = ue_profile [attached_ue_id];
					
					if (ue_profile_ptr->retry_count < max_nb_retry_on_timer_expiry)
						{
						/* Retransmit the "ATTACH ACCEPT" message and increment the counter.	    */
						pkptr = op_pk_copy (ue_profile_ptr->attach_accept_pkptr);
						ue_profile_ptr->retry_count++;
				
						/* Send the message after processing time.                               	*/
						umts_cn_pk_send_delayed (pkptr, ue_profile_ptr);
				
						/* Schedule a new T3350 expiration for the retransmitted packet together	*/
						/* with the IMSI information of the UE.								   	*/
						ue_profile_ptr->t3350_evh = op_intrpt_schedule_self (current_time + t3350, UmtsC_Cn_T3350 + attached_ue_id);
				
						/* This is an ltrace debug statement.                                      */
						if (ltrace_active || op_prg_odb_ltrace_active ("umts_attach"))
							{
							sprintf (str1, "SGSN: RETRY sending ATTACH ACCEPT to UE%d at expiry of", ue_profile_ptr->imsi);
							sprintf (str2, "timer T3350 (t=%f, retry_count=%d)\n", current_time, ue_profile_ptr->retry_count);
							op_prg_odb_print_minor (str1, str2, OPC_NIL);
							}
						}
					 else
						{
						/* Destroy the "ATTACH ACCEPT" packet and transmit the "ATTACH REJECT"		*/
						/* message to the UE because the expected "ATTACH COMPLETE" message was	*/
						/* never received from the UE.												*/
						umts_support_packet_and_ici_destroy (ue_profile_ptr->attach_accept_pkptr);
						ue_profile_ptr->attach_accept_pkptr = OPC_NIL;
						ue_profile_ptr->retry_count         = 0;
					
						sprintf (str1, "UE of IMSI %d", ue_profile_ptr->imsi);
						op_sim_end ("SGSN: At expiry of timer T3350 and reaching the retry limit of sending ATTACH ACCEPT,",
						 		 "sending ATTACH REJECT, which is not modeled yet in release 1.", str1, "");
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (ATTACH) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "ATTACH", "umts_sgsn [ATTACH exit execs]")


			/** state (ATTACH) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "ATTACH", "WAIT", "tr_98", "umts_sgsn [ATTACH -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (PDP ACTIVATE) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "PDP ACTIVATE", state3_enter_exec, "umts_sgsn [PDP ACTIVATE enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [PDP ACTIVATE enter execs]", state3_enter_exec)
				{
				if ((type == OPC_INTRPT_STRM) || (type == OPC_INTRPT_REMOTE))
					{
					if (mt == UmtsC_Ranap_RAB_Assignment_Response)
						{
						/* On receipt of RAB Assignment Response with cause Request Accepted, send ACTIVATE	*/
						/* PDP CONTEXT ACCEPT back to UE.													*/
						umts_cn_act_pdp_accept_send (ptmsi, qos_type, ue_profile_ptr);
						
						/* This is an ltrace debug statement.                                               */
						if (ltrace_active)
							{
							sprintf (str1, "SGSN: Just Sent ACTIVATE PDP CONTEXT ACCEPT to UE%d.", ptmsi);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* Activate PDP context and RAB by setting each flag to ACTIVE in this MS profile.	*/
						ue_profile_ptr->pdp_profile[qos_type].pdp_state = UmtsC_Active;
						ue_profile_ptr->pdp_profile[qos_type].rab_setup_f_attr = OPC_TRUE;
				
						/* Check if a copy of the request pdp activation packet is still stored for 		*/
						/* retransmission, then destroy it.													*/
						umts_cn_req_pdp_act_pk_delete (&(ue_profile_ptr->pdp_profile [qos_type]));
						
						/* Now, check if packets waiting to be sent to destination.	If yes, send all the	*/
						/* packets on queue to the UTRAN.													*/
						if (op_subq_empty (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type) == OPC_FALSE)
							{
							/* First cancel the holding timer that keeps track of the next packet that		*/
							/* should be deleted on the SGSN buffer queue.									*/
							if (op_ev_valid (ue_profile_ptr->pdp_profile[qos_type].hold_time_evh))
								op_ev_cancel (ue_profile_ptr->pdp_profile[qos_type].hold_time_evh);
				
							/* Send all packets on queue to the UTRAN.										*/		
							nb_pkts = op_subq_stat (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QSTAT_PKSIZE);
							for (i = 0; i < nb_pkts; i++)
								{
								s_pkptr = op_subq_pk_remove (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QPOS_HEAD);
								pdu_iciptr = op_pk_ici_get (s_pkptr);
								
								if (qos_type == UMTSC_QOS_SIG_INDEX && op_subq_stat (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QSTAT_DELAY) > UMTSC_SIG_MSG_PERISHABILITY)
									{
									op_pk_destroy (s_pkptr);
									}
								else
									{
									ue_profile_ptr->pdp_profile[qos_type].pdcp_snd++;
									ue_profile_ptr->pdp_profile[qos_type].gtp_snd++;
									umts_cn_pk_send_delayed (s_pkptr, ue_profile_ptr);				
									}
								}
							}
						}
				
					 if (mt == UmtsC_Gsm_Activate_PDP_Request)
						{
						/* Obtain the pdp related information.												*/
						/* Identify the UE that sent us the PDP context activation request.					*/
						op_ici_attr_get (pdu_iciptr, "src_imsi", &ptmsi);
						attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
				
						/* This is an ltrace debug statement.                                               */
						if (ltrace_active)
							{
							sprintf (str1, "SGSN: Just received ACTIVATE PDP CONTEXT REQUEST from UE%d.", ptmsi);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* Check if the UE is in connected state. If not, the attach complete message was	*/
						/* never received from the UE.														*/
						if (ue_profile[attached_ue_id]->ms_status_f == CONNECTED)
							{
							ue_profile_ptr = ue_profile [attached_ue_id];
				
							/* Save requested profile for this UE. 											*/
							op_pk_nfd_get (pkptr, "requested_QoS", &qos_profile_ptr);
							qos_type = qos_profile_ptr->traffic_class;
							
							/* Store the pdp profile information if the tunnel has not been requested.		*/
							/* Otherwise, while a PDP context is waiting for a tunnel all subsequent PDP	*/
							/* requests comming from UE will be ignored.									*/
							if (ue_profile_ptr->pdp_profile [qos_type].awaiting_tunnel == OPC_FALSE &&
								ue_profile_ptr->pdp_profile [qos_type].tunnel_ready == OPC_FALSE)
								{
								/* Get the pdp QoS profile.													*/
								ue_profile_ptr->pdp_profile [qos_type].qos = *qos_profile_ptr;
								pdp_profile_ptr = &(ue_profile_ptr->pdp_profile [qos_type]);
							
								/* Also retrieve PDP address and NSAPI information from the request packet.	*/
								op_pk_nfd_get (pkptr, "PDP_address",     &(pdp_profile_ptr->pdp_addr));
								op_pk_nfd_get (pkptr, "requested_NSAPI", &(pdp_profile_ptr->nsapi));
								
								/* Check if IP module is present in this SGSN node. This is use for 		*/
								/* compatibility with umts station models.									*/
								if (ip_module)
									{
									/* Send a Create PDP Context Request to the GGSN. This will activate a	*/
									/* GTP tunnel for this PDP context.										*/
									umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_CREATE_PDP_REQ, ue_profile_ptr->pdp_profile [qos_type].pdp_addr, 
										qos_type, IPC_ADDR_INVALID, UMTSC_GTP_NOT_USED, UmtsC_Uplink);
				
									/* Mark this PDP context as waiting for a tunnel.						*/
									ue_profile_ptr->pdp_profile [qos_type].awaiting_tunnel = OPC_TRUE;
									}
								else
									{
									ue_profile_ptr->pdp_profile [qos_type].tunnel_ready = OPC_TRUE;
									rab_assgt_req_send_f = OPC_TRUE;
									}
								}
							
							/* Free the structure field that was removed from the packet.					*/
							op_prg_mem_free (qos_profile_ptr);
				
							/* Destroy the activation request packet since we are done with it.				*/
							op_pk_destroy (pkptr);
								
							}
						else
							{
							/* Reset the UE status to DETACHED.												*/
							ms_status = DETACHED;
							
							/* Destroy ACTIVATE PDP CONTEXT REQUEST. Invalid message when UE is not attach.	*/
							op_pk_destroy (pkptr);
							}
						}
				
					 /* If a response has been received from GTP, process it. Or if using station models, 	*/
					 /* proceed with the PDP contect activation.											*/
					 if (mt == GTP_RESPONSE || (mt == UmtsC_Gsm_Activate_PDP_Request && !ip_module && rab_assgt_req_send_f))
						{
						/* Check if an IP module is running on this SGSN node.								*/
						if (ip_module)
							{
							/* Get UE's PTMSI address from its IP address.									*/
							ptmsi = umts_cn_ptmsi_from_ip_addr_obtain (ue_addr);			
				
							/* Identify the UE that sent us the PDP context activation request.				*/
							attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
							ue_profile_ptr = ue_profile [attached_ue_id];
							pdp_profile_ptr = &(ue_profile_ptr->pdp_profile [qos_type]);
				
							/* Process the casue that comes thogether with the message.						*/
							if (gtp_cause != UmtsC_Gtp_Request_Accepted)
								{
								/* If the create pdp context request is no accepted, notify the UE.			*/
								umts_cn_act_pdp_reject_send (ptmsi, qos_type, ue_profile_ptr, current_time, attached_ue_id);
					
								/* Check if a copy of the request pdp activation packet	is still stored for */
								/* retransmission, then destroy it.											*/
								umts_cn_req_pdp_act_pk_delete (pdp_profile_ptr);
				
								/* Suspend the RAB setup.													*/
								ms_status = -1;
					
								/* This is an ltrace debug statement.                                       */
								if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
									{
									strcpy (str2, " with cause: 'No resources Available', PDP was rejected.");
									}
								}
							else
								{
								/* This is an ltrace debug statement.                                       */
								if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
									{
									strcpy (str2, " with cause: 'Request Accepted', PDP was accepted.");					
									}
								
								/* This pdp is no longer waiting for a GTP tunnel.							*/
								ue_profile_ptr->pdp_profile [qos_type].awaiting_tunnel = OPC_FALSE;
								ue_profile_ptr->pdp_profile [qos_type].tunnel_ready = OPC_TRUE;
				
								/* Set the PDP as connected, so a RAB setup will start.						*/				
								ms_status = CONNECTED;				
								}
				
							/* This is an ltrace debug statement.                                			*/
							if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
								{
								sprintf (str1, "SGSN: Just received CREATE_PDP_CONTEXT_RESPONSE from GGSN.");
								op_prg_odb_print_minor (str1, str2, OPC_NIL);
								}
							}
						else
							{
							/* Set the PDP as connected, so a RAB setup will start.							*/
							ms_status = CONNECTED;
							}
						
						/* Check whether we receive the same PDP context activation request before. This 	*/
						/* may happen if our previous accept packet was not received by the UE.				*/
						if (pdp_profile_ptr->pdp_state == UmtsC_Active)
							{
							/* Duplicate activation request. Reset the profile information.					*/
							pdp_profile_ptr->pdp_state 	   	  = UmtsC_Inactive;
							pdp_profile_ptr->rab_id    	   	  = -1;
							pdp_profile_ptr->rab_setup_f_attr = OPC_FALSE;
							pdp_profile_ptr->rab_renegotiated = OPC_FALSE; 
							
							/* Also reset the corresponding service request count.							*/
							count_service_request[attached_ue_id][qos_type] = 0;
							}
							
						/* Stop timer T3385 if required 													*/
						if (op_ev_valid (pdp_profile_ptr->t3385_evh))
							{
							/* Cancel the timer T3385 when timer is still running.							*/
							op_ev_cancel (pdp_profile_ptr->t3385_evh);
							
							/* Reset the retry count.														*/
							pdp_profile_ptr->retry_count = 0;
							}
						
						/* Check if there is currently a RAB ASSIGNMENT REQUEST on queue, i.e. if timer 	*/
						/* Trab_asgt is still running or not. If so, remove RAB ASSIGNMENT REQUEST from		*/
						/* queue and replace it with new RAB ASSIGNMENT REQUEST.							*/
						if (op_ev_valid (pdp_profile_ptr->trab_assgt_evh))
							{
							/* Cancel the timer Trab_assgt when timer is still running.						*/
							op_ev_cancel (pdp_profile_ptr->trab_assgt_evh);
						
							/* Remove request that was put on queue in case retransmission would have been	*/
							/* required.																	*/
							umts_cn_rab_assgt_req_copy_destroy (pdp_profile_ptr);
							}
				
						/* Even if the PDP context has not been activated yet, use the transfer delay of 	*/
						/* the PDP context to be activated. If packets stay on queue longer than this 		*/
						/* delay, they are dropped. This is used to prevent buffer overflow or when there 	*/
						/* is no capacity available and packets are queued at the SGSN waiting. Only the 	*/
						/* conversational and streaming traffic classes use transfer delay.					*/
						subq_index = attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type;
						if ((pdp_profile_ptr->qos.transfer_delay != 65535) &&
							(op_subq_empty (subq_index) == OPC_FALSE))
							{
							/* Convert transfer delay from milliseconds to seconds.							*/
							transfer_delay = pdp_profile_ptr->qos.transfer_delay / 1000.0;
						 
							num_pkts = op_subq_stat (subq_index, OPC_QSTAT_PKSIZE);
							for (i = 0; i < num_pkts; i++)
								{
								pkptr = op_subq_pk_access (subq_index, i);
								if (op_q_wait_time (pkptr) >= (transfer_delay - UMTSC_PRECISION_RECOVERY))
									{
									pkptr = op_subq_pk_remove (subq_index, i);
									op_ici_destroy (op_pk_ici_get (pkptr));
									op_pk_destroy (pkptr);
									i--;
									num_pkts--;
									}
								}
						 
							if (op_subq_empty (subq_index) == OPC_FALSE)
								{
								/* Then, set the holding timer for the next packet at head of queue.		*/
								pkptr = op_subq_pk_access (subq_index, OPC_QPOS_HEAD);
							 
								/* Start the holding timer for the oldest packet on queue.					*/
								pdp_profile_ptr->hold_time_evh = op_intrpt_schedule_self (op_q_insert_time (pkptr) + transfer_delay, 
															 UmtsC_Cn_Hold_Timer + attached_ue_id + (qos_type << MASK_ID_BITS));
								}
							}
						/* Setup RAB with UE on receipt of ACTIVATE PDP CONTEXT REQUEST. (25.413)			*/
						}
					}
				
				if (type == OPC_INTRPT_SELF)
					{
					if ((code & TIMER_MASK) == UmtsC_Cn_T3385)
						{
						/* Timer T3385 just expired. Resend REQUEST_PDP_CONTEXT_ACTIVATION 					*/
				
						/* Extract UE and QoS information from the interrupt code.							*/
						attached_ue_id = code & UE_ID_MASK;
						qos_type       = (code & QOS_MASK) >> MASK_ID_BITS;
						
						/* Retrieve PDP profile for quick access.											*/
						pdp_profile_ptr = &(ue_profile [attached_ue_id]->pdp_profile [qos_type]);
						
						/* Check the retry count and make sure that we don't exceed the maximum number of	*/
						/* retransmissions.																	*/
						if (pdp_profile_ptr->retry_count < max_nb_retry_on_timer_expiry)
							{
							/* Increment the retry count.													*/
							pdp_profile_ptr->retry_count++;
				
							/* Perform the retransmission.													*/
							copy_pkptr = umts_sgsn_packet_and_ici_copy (pdp_profile_ptr->req_pdp_act_pkptr);
							umts_cn_sig_msg_queue (copy_pkptr, ue_profile [attached_ue_id], qos_type);
				
							/* Schedule the timer of the retransmission.									*/
							pdp_profile_ptr->t3385_evh = op_intrpt_schedule_self (current_time + t3385, code);
				
							/* Print an ltrace debug statement if enabled.									*/
							if (ltrace_active)
								{
								sprintf (str1, "SGSN: Retry sending the REQUEST_PDP_CONTEXT_ACTIVATION to UE%d at", ue_profile [attached_ue_id]->imsi);
								sprintf (str2, "expiry of timer T3385 (t=%f, qos=%d, retry_count=%d).", current_time, qos_type, pdp_profile_ptr->retry_count);
								op_prg_odb_print_minor (str1, str2, OPC_NIL);
								}
							}
						else
							{
							/* The procedure that handles the case when T3385 expires but the number of		*/
							/* retry exceeded the maximum number of retransmission has not been modeled		*/
							/* yet. Not action is taken at this point.										*/
							op_ici_destroy (op_pk_ici_get (pdp_profile_ptr->req_pdp_act_pkptr));
							op_pk_destroy (pdp_profile_ptr->req_pdp_act_pkptr);
							pdp_profile_ptr->req_pdp_act_pkptr = OPC_NIL;
							
							/* Print an ltrace debug statement if enabled.									*/
							if (ltrace_active)
								{
								sprintf (str1, "SGSN: Timer T3385 just expired and number of retry exceeded allowable value;");
								sprintf (str2, "no action taken in release 1; destroy packet.");
								op_prg_odb_print_minor (str1, str2, OPC_NIL);
								}
							}				
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (PDP ACTIVATE) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "PDP ACTIVATE", "umts_sgsn [PDP ACTIVATE exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [PDP ACTIVATE exit execs]", state3_exit_exec)
				{
				/* On receipt of PDP CONTEXT ACTIVATION REQUEST	*/
				/* setup RAB.									*/
				
				/* On receipt of RAB ASSIGNMENT RESPONSE with	*/
				/* no PDP context activate yet, activate PDP	*/
				/* context profile and send PDP CONTEXT ACTIVATE*/
				/* RESPONSE to MS.								*/
				/* With GGSN, first sends CREATE PDP CONTEXT	*/
				/* REQUEST to GGSN. On receipt of CREATE PDP	*/
				/* CONTEXT RESPONSE, send PDP CONTEXT ACTIVATE	*/
				/* RESPONSE to MS and update PDP context profile*/
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (PDP ACTIVATE) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_sgsn [PDP ACTIVATE trans conditions]", state3_trans_conds)
			FSM_INIT_COND ((CONN_M && PDP_REQ) || (GTP_READY))
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("PDP ACTIVATE")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "(CONN_M && PDP_REQ) || (GTP_READY)", "", "PDP ACTIVATE", "RAB SETUP", "tr_108", "umts_sgsn [PDP ACTIVATE -> RAB SETUP : (CONN_M && PDP_REQ) || (GTP_READY) / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "PDP ACTIVATE", "WAIT", "tr_107", "umts_sgsn [PDP ACTIVATE -> WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (RAB SETUP) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "RAB SETUP", state4_enter_exec, "umts_sgsn [RAB SETUP enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [RAB SETUP enter execs]", state4_enter_exec)
				{
				if ((type == OPC_INTRPT_STRM) || (type == OPC_INTRPT_REMOTE))
					{
					if ((mt == UmtsC_Gsm_Activate_PDP_Request && !ip_module && rab_assgt_req_send_f) || 		
						(mt == UmtsC_Gmm_Service_Request) || 
						(mt == GTP_RESPONSE) ||
						/* Upon a MODIFY PDP CONTEXT ACCEPT message, need to set up this existing 	*/
						/* RAB one more time with UTRAN.											*/
						(mt == UmtsC_Gsm_Modify_PDP_Accept_From_UE))
						{
						/* Check if a response came back from GTP module.							*/
						if (mt == GTP_RESPONSE)
							{
							/* Send a message to the GTP module in order to create the corresponding*/
							/* tunnel.																*/
							umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_TUNNEL_CREATE, ue_addr, qos_type, 
								(ue_profile [attached_ue_id]->srnc_ip_addr), UMTSC_GTP_TUNNEL_STATUS_INACTIVE, UmtsC_Downlink);
							}
						
						if (mt == UmtsC_Gsm_Modify_PDP_Accept_From_UE)
							/* Modify RAB with UE on receipt of ACTIVATE PDP CONTEXT REQUEST 		*/
							/* (25.946).															*/
							umts_cn_rab_assgt_req_send (ptmsi, qos_type, current_time, OPC_TRUE);
						else
							/* Setup RAB with UE on receipt of ACTIVATE PDP CONTEXT REQUEST 		*/
							/* (25.413).															*/
							umts_cn_rab_assgt_req_send (ptmsi, qos_type, current_time, OPC_FALSE);
						
						/* Reset the retry counter. At expiry of timer Trabasgt, the RAB ASSIGNMENT	*/
						/* REQUEST will be resent until the queue is empty. If the queue is empty,	*/
						/* it will retry sending the RAB ASSIGNMENT REQUEST until the maximum 		*/
						/* allowable number of retry.												*/
						ue_profile [attached_ue_id]->pdp_profile[qos_type].retry_count = 0;
						}
					if (mt == UmtsC_Ranap_RAB_Assignment_Response)
						{
						/* Identify the UE for which we received the RAB assignment response		*/
						/* from UTRAN.																*/
						op_ici_attr_get (pdu_iciptr, "src_imsi", &ptmsi);
						attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
						
						/* Store the handle to UEs record in a temporary variable for quick access.	*/
						ue_profile_ptr = ue_profile [attached_ue_id];		
						
						/* Check if PDP context is setup for this UE                            	*/
						op_ici_attr_get (pdu_iciptr, "qos",	&qos_type);
						op_pk_nfd_get (pkptr, "RAB_type",	&rab_type);
						op_pk_nfd_get (pkptr, "RAB_id",		&rab_id);
						op_pk_nfd_get (pkptr, "cause",		&cause);
				
						/* Store the handle to PDP profile in a temporary variable for quick access.*/
						pdp_profile_ptr = &(ue_profile_ptr->pdp_profile [qos_type]);
							
						/* This is an ltrace debug statement.                                       */
						if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
							{
							sprintf (str1, "SGSN: Just received RAB_ASSIGNMENT_RESPONSE from UTRAN (UE%d, QoS=%d).", ptmsi, qos_type);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
						
						/* Record the number of requests granted, released, or queued.				*/
						umts_cn_req_stat_record (pdp_profile_ptr, qos_type, rab_type, cause);
						
						/* Destroy the response packet and its ICI.									*/
						op_ici_destroy (pdu_iciptr);
						op_pk_destroy (pkptr);
				
						count_service_request[attached_ue_id][qos_type] = 0;
						
						/* Check type of ASSIGNMENT RESPONSE: If RAB already setup, this is a       */
						/* release. Reset RAB.  If RAB is not setup, this is a new setup. Set RAB   */
						/* If RAB is modified, update RAB.											*/
						if ((rab_type == UmtsC_Rab_Setup) || (rab_type == UmtsC_Rab_Released) ||
							(rab_type == UmtsC_Rab_Modified))
							{
							/* Stop timer TRABAssgt on receipt of RAB ASSIGNMENT RESPONSE.			*/
							if (op_ev_valid (pdp_profile_ptr->trab_assgt_evh))
								{
								op_ev_cancel (pdp_profile_ptr->trab_assgt_evh);
				
								/* Remove RAB Assignment Request from queue for retransmission.     */
								/* Reset retry count to 0.											*/
								umts_cn_rab_assgt_req_copy_destroy (pdp_profile_ptr);				
								}
							else
								{
								if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
									{
									sprintf (str1, "SGSN just received RAB ASSIGNMENT RESPONSE with PTMSI%d", ptmsi);
									sprintf (str2, "and QOS%d for which timer Trabassgt has already expired.", qos_type);
									op_prg_odb_print_minor (str1, str2,
										"A likely cause of this scenario, The timer Trabassgt may",
										"not have a value sufficiently larger than that of Tqueuing.",
										"Choose a smaller Tqueuing or larger Trabassgt value.",
										OPC_NIL);
									}
								/* Write a log message to report this situation.					*/
								umts_cn_rabassgt_response_out_of_time_log_write ();
								}
				
							/* Reset RAB_ID and RAB related flags, depending if it is a SETUP or	*/
							/* RELEASE response.													*/
							/* Add support for RAB modification procedure.							*/
							if ((rab_type == UmtsC_Rab_Released) && (rab_id == pdp_profile_ptr->rab_id))
								{
								pdp_profile_ptr->rab_id           	= -1;
								pdp_profile_ptr->rab_setup_f_attr 	= OPC_FALSE;
								pdp_profile_ptr->rab_renegotiated = OPC_FALSE;
								
								/* Check the release cause for this RAB release. 					*/
								if (cause == UmtsC_Connection_With_Ue_Lost)
									{
									/* RAB release was forced by RNC due to a failure to comunicate	*/
									/* with the UE. The current QoS for the UE will be locked for 	*/
									/* rest of the simulation.										*/
									pdp_profile_ptr->locked = OPC_TRUE;
									}
								
								/* If this is node is running IP and this is not a CN node, inform 	*/
								/* the GGSN about this event.										*/
								if (ip_module)
									{
									/* Inform to GGSN that a tunnel has been deactivated.			*/
									umts_sgsn_gtp_tunnel_standby (pdp_profile_ptr->pdp_addr, qos_type);									
									}				
								
								/* Check if the pending PDP context modification request targets to */
								/* the same RAB in this RELEASE request. If so, cancel the pending	*/
								/* request.															*/
								if (pdp_profile_ptr->mod_pdp_req_pkptr != OPC_NIL &&
									op_ev_valid (pdp_profile_ptr->t3386_evh))
									{
									req_pk_iciptr = op_pk_ici_get (pdp_profile_ptr->mod_pdp_req_pkptr);
									op_ici_attr_get (req_pk_iciptr, "src_imsi", &req_ptmsi);
									op_ici_attr_get (req_pk_iciptr, 	"qos",	&req_qos);
									
									if (qos_type == req_qos && req_ptmsi == ptmsi)
										{
										/* Destory the request packet.								*/
										umts_sgsn_mod_pdp_req_copy_destroy (pdp_profile_ptr);
										/* Cancel Timer 3386.										*/
										op_ev_cancel (pdp_profile_ptr->t3386_evh);
										
										if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
											{
											sprintf (str1, "SGSN: RAB (RAB_ID=%d) of a pending PDP Context Modificaiton request.", rab_id);
											sprintf (str2, "for UE(imsi%d, QoS%d) has been released; Just cancelled the request.", ue_profile_ptr->imsi, qos_type);
											op_prg_odb_print_minor (str1, str2, OPC_NIL);
											}
										}
									}
								}
							else if ((rab_type == UmtsC_Rab_Setup) && (rab_id != pdp_profile_ptr->rab_id))
								{
								pdp_profile_ptr->rab_id           = rab_id;
								pdp_profile_ptr->rab_setup_f_attr = OPC_TRUE;
								pdp_profile_ptr->awaiting_rab     = OPC_FALSE;
				
								/* If IP is enabled, activate the corresponding tunnels.			*/
								if (ip_module)
									{
									/* Send messages to GTP module indicating the activation of the	*/
									/* tunnels.														*/
									umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_TUNNEL_ACTIVATE, pdp_profile_ptr->pdp_addr, 
										qos_type, ue_profile_ptr->srnc_ip_addr, UMTSC_GTP_NOT_USED, UmtsC_Uplink);
									umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_TUNNEL_ACTIVATE, pdp_profile_ptr->pdp_addr, 
										qos_type, ue_profile_ptr->srnc_ip_addr, UMTSC_GTP_NOT_USED, UmtsC_Downlink);
									}
								}
				
							else if ((rab_type == UmtsC_Rab_Modified) && (rab_id == pdp_profile_ptr->rab_id))
								{
								/* Only active RABs can be modified.								*/
								if (pdp_profile_ptr->rab_setup_f_attr == OPC_TRUE)
									{					
									pdp_profile_ptr->awaiting_rab     = OPC_FALSE;									
									pdp_profile_ptr->rab_renegotiated = OPC_TRUE;
									
									/* The received RAB Assignment Complete response marks the 		*/
									/* success of the PDP Context modification process. From now on */
									/* the new QoS will be used. So update the PDP context to the	*/
									/* negotiated value.											*/
									pdp_profile_ptr = &(ue_profile_ptr->pdp_profile [qos_type]);
									pdp_profile_ptr->qos.current_bitrate_uplink = pdp_profile_ptr->qos_neg.bitrate_uplink;
									pdp_profile_ptr->qos.current_bitrate_downlink = pdp_profile_ptr->qos_neg.bitrate_downlink;
									
									if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
										{
										sprintf (str1, "SGSN: Update PDP context with new bit rates uplink (%fkbps), downlink (%fkbps)", 
												pdp_profile_ptr->qos.current_bitrate_uplink, pdp_profile_ptr->qos.current_bitrate_downlink);
										sprintf (str2, "for UE(imsi%d, QoS%d); ", ue_profile_ptr->imsi, qos_type);
										op_prg_odb_print_minor (str1, str2, OPC_NIL);
										}
									
									/* Compute the PDP modificaiton delay and write the stat.		*/
									if (pdp_profile_ptr->mod_pdp_req_time < current_time)
										{
										op_stat_write (local_pdp_mod_delay, current_time - pdp_profile_ptr->mod_pdp_req_time);
										}
									else
										{
										sprintf (str1, "SGSN: Invalid PDP modification request time for UE(imsi%d, QoS%d)", ue_profile_ptr->imsi, qos_type);
										umts_cn_sim_end (str1, OPC_NIL, OPC_NIL);
										}						
									}
								/* Print an ODB trace message if enabled.							*/
								else if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
									{
									sprintf (str1, "SGSN: The RAB to be modified is NOT active");
									sprintf (str2, "for UE(imsi%d, QoS%d); No action wil be taken.",
										ue_profile [attached_ue_id]->imsi, qos_type);
									op_prg_odb_print_minor (str1, str2, OPC_NIL);
									}
								}
							else
								{
								/* This message is a duplicate. Discard and return to WAIT state.	*/
								mt = -1;
								}
				
							/* RAB Setup, Release or Modify was successful.							*/
							if (pdp_profile_ptr->pdp_state == UmtsC_Inactive)
								pdp_context_f = OPC_FALSE;
							else
								{
								pdp_context_f = OPC_TRUE;
				
								/* Check if packets waiting to be sent to the destination.			*/
								/* Once PDP and RAB setup, send all packets on queue to UTRAN.		*/
								if ((op_subq_empty (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type) == OPC_FALSE) &&
									(pdp_profile_ptr->rab_setup_f_attr == OPC_TRUE))
									{
									/* First cancel the holding timer that keeps track of the next	*/
									/* packet that should be deleted on the SGSN buffer queue.		*/
									if (op_ev_valid (pdp_profile_ptr->hold_time_evh))
										op_ev_cancel (pdp_profile_ptr->hold_time_evh);
									
									/* Send all packets on queue to the UTRAN.						*/
									nb_pkts = op_subq_stat (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QSTAT_PKSIZE);
									
									for (i = 0; i < nb_pkts; i++)
										{
										pkptr = op_subq_pk_remove (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QPOS_HEAD);
										pdu_iciptr = op_pk_ici_get (pkptr);
				
										if (qos_type == UMTSC_QOS_SIG_INDEX && op_subq_stat (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QSTAT_DELAY) > UMTSC_SIG_MSG_PERISHABILITY)
											{
											op_pk_destroy (pkptr);
											}
										else
											{
											pdp_profile_ptr->pdcp_snd++;
											pdp_profile_ptr->gtp_snd++;
											
											/* Send the packet to RNC.									*/
											umts_cn_pk_send_delayed (pkptr, ue_profile_ptr);
											}
										}
									}	
								else if (pdp_profile_ptr->locked == OPC_TRUE)
									{
									/* First cancel the holding timer that keeps track of the next	*/
									/* packet that should be deleted on the SGSN buffer queue.		*/
									if (op_ev_valid (pdp_profile_ptr->hold_time_evh))
										op_ev_cancel (pdp_profile_ptr->hold_time_evh);
				
									/* Destroy all packets on this queue.							*/
									nb_pkts = op_subq_stat (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QSTAT_PKSIZE);
									for (i = 0; i < nb_pkts; i++)
										{
										pkptr = op_subq_pk_remove (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QPOS_HEAD);
										pdu_iciptr = op_pk_ici_get (pkptr);
				
										/* Destroy the associated Ici.								*/
										if (pdu_iciptr != OPC_NIL)
											op_ici_destroy (pdu_iciptr);
				
										/* Destroy the packet.										*/
										op_pk_destroy (pkptr);						
										}
									}			   
								else if (op_subq_empty (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type) == OPC_FALSE) 
									{
									/* We just completed successfully releasing the RAB, but there	*/
									/* are packets waiting in the queue for the same UE and QoS		*/
									/* class. This situation can happen if we receive packets for	*/
									/* this UE and QoS class during the RAB release procedure,		*/
									/* which becomes more likely especially if the RAB Assignment	*/
									/* Request was retransmitted one or more times.	Since there are	*/
									/* packets waiting, re-establish a RAB with the same UE for the	*/
									/* same QoS.													*/
									umts_cn_rab_assgt_req_send (ptmsi, qos_type, current_time, OPC_FALSE);
										
									/* Print a debug statement if enabled.							*/
									if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
										{
										sprintf (str1, "SGSN: Due to packets in the queue, sending RAB Assignment");
										sprintf (str2, "Request to UTRAN to setup RAB for UE%d QoS%d.", ptmsi, qos_type);
										op_prg_odb_print_minor (str1, str2, OPC_NIL);
										}
									}
								}			
							}
						else
							{
							pdp_context_f = OPC_TRUE;
				
							if (rab_type == UmtsC_Rab_Queued)
								{
								/* This is an ltrace debug statement.                               */
								if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
									{
									sprintf (str1, "SGSN: Just received RAB ASSIGNMENT RESPONSE indicating that the");
									sprintf (str2, "request was queued at UTRAN (UE%d, qos=%d, t=%f).", ptmsi, qos_type, current_time);
									op_prg_odb_print_minor (str1, str2, OPC_NIL);
									}
								}
							else if (rab_type == UmtsC_Rab_Failed_Setup || rab_type == UmtsC_Rab_Failed_Modified)
								{
								/* Stop timer TRABAssgt 											*/
								pdp_profile_ptr = &(ue_profile_ptr->pdp_profile [qos_type]);
								if (op_ev_valid (pdp_profile_ptr->trab_assgt_evh))
									op_ev_cancel (pdp_profile_ptr->trab_assgt_evh);
				
								/* If there is still packets on queue, resend the RAB Assignment	*/
								/* Request message (only for now). Similarly we need to retry if	*/
								/* that was originally requested by UE via a service request.		*/
								/* Also, make sure the RAB Assignment Request packet is valid, 		*/
								/* otherwise RNC is sending this RAB Response failure out of time	*/
								/* (after TRABAssgn timer already expired). In this case do not		*/
								/* retry the RAB request procedure.									*/
								
								/* If RAB modification procedure failed. We follow the same logic 	*/
								/* of handeling setup failure.										*/
								if ((pdp_profile_ptr->rab_assgt_req_pkptr != OPC_NIL) &&
									((op_subq_stat (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QSTAT_PKSIZE) > 0) ||
									(pdp_profile_ptr->awaiting_rab == OPC_TRUE)))
									{
									copy_pkptr = umts_sgsn_packet_and_ici_copy (pdp_profile_ptr->rab_assgt_req_pkptr);
											
									/* Can try requesting RAB with different QoS profile. The		*/
									/* number of retry is implementation dependent. Currently,		*/
									/* requesting different QoS profile is not supported. Thus, the	*/
									/* same QoS profile is requested again up to					*/
									/* max_nb_retry_on_failure.										*/
									umts_cn_sig_msg_queue (copy_pkptr, ue_profile_ptr, qos_type);
									pdp_profile_ptr->retry_count++;
				
									pdp_profile_ptr->trab_assgt_evh = op_intrpt_schedule_self (current_time + trab_assgt, 
										UmtsC_Cn_Trab_Assgt + attached_ue_id + (qos_type << MASK_ID_BITS));
				
									/* This is a debug statement if enabled.						*/
									if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
										{
										sprintf (str1, "SGSN: Just received FAILED SETUP (UE%d), retry sending the", ptmsi);
										sprintf (str2, "RAB ASSIGNMENT REQUEST (t=%f, retry_count=%d).",
											current_time, pdp_profile_ptr->retry_count);
										op_prg_odb_print_minor (str1, str2, OPC_NIL);
										}
									}
								else	
									{
									/* Since we don't have any data packets to send anymore, don't	*/
									/* retransmit the assignment request and destroy the copy we	*/
									/* kept for retransmissions.									*/
									umts_cn_rab_assgt_req_copy_destroy (pdp_profile_ptr);
											
									/* If the RAB ASSIGNMENT was unsuccessfull while in the process	*/
									/* of setting up a PDP CONTEXT for this UE. Send an PDP CONTEXT	*/
									/* ACTIVATION REJECT to the UE. The UE may then decide to retry	*/
									/* or cancel the PDP context activation procedure. Could also	*/
									/* decide to setup PDP context even if the RAB assignment was	*/
									/* unsuccessfull... Furthermore, if PDP already established, a	*/
									/* PDP MODIFY or PDP RELEASE could be sent in that case.		*/
									if (pdp_profile_ptr->pdp_state == UmtsC_Inactive)
										{
										/* If ip module is active inform gtp that the PDP context	*/
										/* was rejected, so the corresponding gtp tunnel gets close.*/	
										if (ip_module && pdp_profile_ptr->tunnel_ready == OPC_TRUE)
											{
											/* Mark this PDP context as waiting for a tunnel.		*/
											pdp_profile_ptr->awaiting_tunnel = OPC_FALSE;
											pdp_profile_ptr->tunnel_ready = OPC_FALSE;
													
											/* Send a Delete PDP Context Request to the GGSN. This 	*/
											/* will deactivate the GTP tunnel for this PDP context.	*/
											umts_sgsn_gtp_command_send (UMTSC_GTP_CMD_DEL_PDP_REQ, pdp_profile_ptr->pdp_addr, qos_type, IPC_ADDR_INVALID, UMTSC_GTP_NOT_USED, UmtsC_Uplink);
											}
				
										/* Send pdp reject message to UE.							*/
										umts_cn_act_pdp_reject_send (ptmsi, qos_type, ue_profile_ptr, current_time, attached_ue_id);
				
										/* Check if a copy of the request pdp activation packet		*/
										/* is still stored for retransmission, then destroy it.		*/
										umts_cn_req_pdp_act_pk_delete (&(ue_profile_ptr->pdp_profile [qos_type]));
										}
									else
										{
										/* If this is node is running IP and this is not a CN node, inform the GGSN	*/
										/* about this event.														*/
										if (ip_module)
											{
											/* Inform to GGSN that a tunnel has been deactivated.	*/
											umts_sgsn_gtp_tunnel_standby (pdp_profile_ptr->pdp_addr, qos_type);														
											}
										}
									}
								}
							}
						}
					 
					if (mt == UmtsC_Ranap_RAB_Release_Request)
						{
						op_ici_attr_get (pdu_iciptr, "src_imsi", &ptmsi);
						op_ici_attr_get (pdu_iciptr, "qos", &qos_type);
						op_pk_nfd_get (pkptr, "RAB_id", &rab_id);
						op_pk_nfd_get (pkptr, "cause", &cause);
				
						/* This is an ltrace debug statement.                                		*/
						if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
							{
							sprintf (str1, "SGSN: Just received RAB RELEASE REQUEST (rab_id=%d, cause=%d) from UE%d (QoS=%d).", rab_id, cause, ptmsi, qos_type);
							op_prg_odb_print_minor (str1, "Sending RAB Assignment Request of type RELEASE to serving UTRAN.", OPC_NIL);
							}
				
						/* Destroy the RAB release request packet and its ICI since we are done		*/
						/* with them.																*/
						op_ici_destroy (pdu_iciptr);
						op_pk_destroy (pkptr);
						
						/* Identify the UE for which we received the RAB assignment response		*/
						/* from UTRAN.																*/
						attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
				
						/* Before releasing the channel, check the status of the PDP activation.	*/
						/* If the PDP is not active yet, the SGSN will not release the channel.		*/
						/* If the PDP is active, the SGSN will release the channel. This action		*/
						/* is taken to prevent a channel to be released with synchronization		*/
						/* problem occuring on receipt of a new PDP context activation request 		*/
						/* because the UE has released the channel but neither the RNC nor the 		*/
						/* SGSN have received the release complete yet and think the channel is		*/
						/* still setup.																*/
						if (ue_profile [attached_ue_id]->pdp_profile[qos_type].pdp_state == UmtsC_Active)
							{
							/* Upon reception of RAB Release Request from UE, send a RAB Assignment	*/
							/* Request of type "Released" to UTRAN serving to UE.					*/
							umts_cn_rab_assgt_req_release (ptmsi, qos_type, rab_id, cause, current_time);
				
							/* Set the corresponding GTP tunnel to standby state.					*/
							if (ip_module)
								{
								/* Inform GTP that the tunnel has been deactivated (standby). From 	*/
								/* now on all traffic comming through this tunnel will not be 		*/
								/* forwarded to the RNC (this RAB is under release procedure so no 	*/
								/* data packets should be forwarded from this point).				*/
								umts_sgsn_gtp_tunnel_standby (ue_profile [attached_ue_id]->pdp_profile[qos_type].pdp_addr, qos_type);									
								}
							
							/* Check the cause for this RAB release.								*/
							if (cause == UmtsC_Connection_With_Ue_Lost)
								{
								/* UTRAN lost communication with UE when running RLC Acknowledge	*/
								/* Mode. The current QoS for this UE will be locked for the rest	*/
								/* of the simulation. 												*/
								ue_profile [attached_ue_id]->pdp_profile[qos_type].locked = OPC_TRUE;
								}
							}
						else
							{
							/* This is an ltrace debug statement.                                	*/
							if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
								{
								sprintf (str1, "SGSN: Received RAB RELEASE REQUEST while in the process of activating the PDP context.");
								sprintf (str2, "(ptmsi=%d, qos=%d). SGSN does not release the channel (rab_id=%d) in this case.", ptmsi, qos_type, rab_id); 
								op_prg_odb_print_minor (str1, str2, OPC_NIL);
								}
							}
						}
					}
				
				if (type == OPC_INTRPT_SELF)
					{
					 if ((code & TIMER_MASK) == UmtsC_Cn_Trab_Assgt)
						{
						/* Timer TRAB_ASSGT just expired. Resend AB ASSIGNMENT REQUEST to UTRAN if	*/
						/* necessary.																*/
				
						/* Extract UE and QoS information from the interrupt code.					*/
						attached_ue_id = code & UE_ID_MASK;
						qos_type       = (code & QOS_MASK) >> MASK_ID_BITS;
						
						/* Retrieve PDP profile for quick access.									*/
						pdp_profile_ptr = &(ue_profile [attached_ue_id]->pdp_profile [qos_type]);
						
						/* If there is still packets on queue, resend the RAB Assignment Request	*/
						/* message.																	*/
						if (op_subq_stat (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, OPC_QSTAT_PKSIZE) > 0)
							{
							copy_pkptr = umts_sgsn_packet_and_ici_copy (pdp_profile_ptr->rab_assgt_req_pkptr);
									
							/* Send packet to the UTRAN delayed by the processing time.				*/
							umts_cn_sig_msg_queue (copy_pkptr, ue_profile [attached_ue_id], qos_type);
				
							/* Schedule the expiry of the next timer Trabassgt.						*/
							pdp_profile_ptr->trab_assgt_evh = op_intrpt_schedule_self (current_time + trab_assgt, code);
				
							/* Print an ODB trace message if enabled.								*/
							if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
								{
								sprintf (str1, "SGSN: Retry sending the RAB ASSIGNMENT REQUEST to UE%d at expiry", ue_profile [attached_ue_id]->imsi);
								sprintf (str2, "of timer TRABAssgt (retry_count=%d, QoS=%d).", pdp_profile_ptr->retry_count, qos_type);
								op_prg_odb_print_minor (str1, str2, OPC_NIL);
								}
							}
						else
							{
							if (pdp_profile_ptr->retry_count < max_nb_retry_on_timer_expiry)
								{
								/* The procedure when TRABAssgt timer expires and the number of		*/
								/* retry does not exceed the maximum allowed number, retry sending	*/
								/* the RAB ASSIGNMENT REQUEST.										*/
								copy_pkptr = umts_sgsn_packet_and_ici_copy (pdp_profile_ptr->rab_assgt_req_pkptr);
				
								/* Send packet to the UTRAN delayed by the processing time.			*/
								umts_cn_sig_msg_queue (copy_pkptr, ue_profile [attached_ue_id], qos_type);
				
								/* Schedule the expiry of the next timer Trabassgt.					*/
								pdp_profile_ptr->trab_assgt_evh = op_intrpt_schedule_self (current_time + trab_assgt, code);
										
								/* Update the retry counter.										*/
								pdp_profile_ptr->retry_count++;
										
								/* Print a debug statement if enabled.								*/
								if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
									{
									sprintf (str1, "SGSN: Timer TRABAssgt just expired (UE%d, QoS%d).", ue_profile [attached_ue_id]->imsi, qos_type);
									sprintf (str2, "Resend RAB ASSIGNMENT REQUEST (retry_count=%d)", pdp_profile_ptr->retry_count);
									op_prg_odb_print_minor (str1, str2, OPC_NIL);
									}
								}
							else
								{
								/* When the number of retry exceeds the maximum allowable number,	*/
								/* no action taken in phase 1. Discard packet that was kept for the	*/
								/* retransmissions.													*/
								umts_cn_rab_assgt_req_copy_destroy (pdp_profile_ptr);
				
								/* Print an ODB trace message if enabled.							*/
								if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
									{
									sprintf (str1, "SGSN: Timer TRABAssgt expired and maximum retry count is reached");
									sprintf (str2, "for UE(imsi%d, QoS%d); no action taken in the current release; destroy packet.",
										ue_profile [attached_ue_id]->imsi, qos_type);
									op_prg_odb_print_minor (str1, str2, OPC_NIL);
									}
								}
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (RAB SETUP) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "RAB SETUP", "umts_sgsn [RAB SETUP exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [RAB SETUP exit execs]", state4_exit_exec)
				{
				/* On receipt of RAB ASSIGNMENT RESPONSE, move	*/
				/* to PDP ACTIVATE state if no PDP context yet	*/
				/* and send ACTIVATE PDP CONTEXT RESPONSE to MS	*/
				/* If PDP context, update PDP is required.		*/
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (RAB SETUP) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_sgsn [RAB SETUP trans conditions]", state4_trans_conds)
			FSM_INIT_COND (!PDP_C && RAB_RESP)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("RAB SETUP")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "!PDP_C && RAB_RESP", "", "RAB SETUP", "PDP ACTIVATE", "tr_109", "umts_sgsn [RAB SETUP -> PDP ACTIVATE : !PDP_C && RAB_RESP / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "RAB SETUP", "WAIT", "tr_133", "umts_sgsn [RAB SETUP -> WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (SERVICE REQ) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "SERVICE REQ", state5_enter_exec, "umts_sgsn [SERVICE REQ enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [SERVICE REQ enter execs]", state5_enter_exec)
				{
				/* On receipt of service request, check if UE is in idle-mode or connected-mode. If in idle-mode,       */
				/* perform security functions.																			*/
				
				/* When security functions are completed if	 required, check type of service request: data, signaling,  */
				/* or paging response.  For data service request, re-establish RAB assignment.  For signaling service   */
				/* request,	nothing to do once security is over since user will initiate PDP context activate req.	    */
				if (mt == UmtsC_Gmm_Service_Request)
					{
					op_ici_attr_get (pdu_iciptr, "src_imsi", &ptmsi);
					attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
				
					op_ici_attr_get (pdu_iciptr, "qos", &qos_type);
					op_pk_nfd_get (pkptr, "type", &serv_type);
					op_ici_destroy (pdu_iciptr);
					op_pk_destroy (pkptr);
				
					count_service_request[attached_ue_id][qos_type]++;
				
					/* Only accept first SERVICE REQUEST from UE.  In all other cases, return to WAIT STATE.            */
					if (count_service_request[attached_ue_id][qos_type] == 1)
						{
						if (ue_profile [attached_ue_id]->ms_status_f == IDLE)
							{
							/* Perform Security Functions																*/
							ms_status = IDLE;
				
							/* This is an ltrace debug message.                                                         */
							if (ltrace_active)
								{
								sprintf (str1, "SGSN: Just received SERVICE REQUEST (UE IDLE STATE), (t=%f).", current_time);
								op_prg_odb_print_minor (str1, OPC_NIL);
								}
							}
						else if (ue_profile [attached_ue_id]->ms_status_f == CONNECTED)
							{
							/* This is an ltrace debug message.                                                         */
							if (ltrace_active)
								{
								sprintf (str1, "SGSN: Just received SERVICE REQUEST (UE CONNECTED STATE), (t=%f).", current_time);
								op_prg_odb_print_minor (str1, OPC_NIL);
								}
				
							/* If a SERVICE REQUEST is received at SGSN but SGSN waiting for RAB ASSIGNMENT RESPONSE	*/
							/* from UTRAN, discard SERVICE REQUEST. This would occur for example when the RADIO BEARER	*/
							/* RELEASE COMPLETE message is lost and never received at UTRAN such that UTRAN never		*/
							/* sends the RAB ASSIGNMENT RESPONSE (release) back to SGSN. Similarly ignore the request	*/
							/* if the transport channel for the requested QoS is locked for the requesting UE.			*/ 
							ms_status = CONNECTED;
							if (!op_ev_valid (ue_profile [attached_ue_id]->pdp_profile [qos_type].trab_assgt_evh) &&
								ue_profile [attached_ue_id]->pdp_profile [qos_type].locked == OPC_FALSE)
								{
								if (serv_type == UmtsC_Type_Data)
									{
									/* If the Service Type is "DATA", the UE is already attached, a PDP is already		*/
									/* activated, but no radio bearer is currently activated, check if this is the		*/
									/* first SERVICE REQUEST received. If it is, send a RAB ASSIGNMENT REQUEST to UTRAN	*/
									/* to setup a radio bearer. Otherwise, discard the SERVICE REQUEST if identical. If	*/
									/* not identical, stop the current SERVICE REQUEST and replace it with this new		*/
									/* SERVICE REQUEST. If the PDP is not already activated, send a SERVICE				*/
									/* REQUEST REJECT. If the PDP and the radio bearer are activated, discard the		*/
									/* SERVICE REQUEST.																	*/
									if (ue_profile [attached_ue_id]->pdp_profile [qos_type].pdp_state == UmtsC_Inactive ||
										(ip_module && (((*pdp_tunnels_count) + 1) > max_pdp_tunnels)))
										{
										/* Send SERVICE REQUEST REJECT with cause "NO PDP CONTEXT ACTIVATED". Then,		*/
										/* return to the WAIT STATE.													*/
										rab_setup_f = OPC_TRUE;
										pkptr = op_pk_create_fmt ("umts_gmm_service_reject");
										op_pk_nfd_set (pkptr, "message_id", UmtsC_Gmm_Service_Reject);
										op_pk_nfd_set (pkptr, "pro_dis", UmtsC_GMM);
										op_pk_nfd_set (pkptr, "GMM_cause", UmtsC_Msg_Type_Not_Comp_With_Prot_State);
				
										/* Create and populate the ICI that will be carried along with the signaling	*/
										/* packet.																		*/
										pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
										op_ici_attr_set (pdu_iciptr, "src_imsi", ptmsi);
										op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
										op_ici_attr_set (pdu_iciptr, "qos", qos_type);
										op_pk_ici_set (pkptr, pdu_iciptr);
										umts_cn_sig_msg_queue (pkptr, ue_profile [attached_ue_id], qos_type);
										}
									else
										{
										pdp_context_f = OPC_TRUE;
										if (ue_profile [attached_ue_id]->pdp_profile [qos_type].rab_setup_f_attr == OPC_TRUE)
											{
											/* Discard SERVICE REQUEST and return to WAIT STATE. Temporarily set this	*/
											/* flagto return to WAIT STATE. This flag will be reset to -1 in wait state	*/
											rab_setup_f = OPC_TRUE;
											}
										else
											{
											/* Setup a radio bearer by sending a RAB ASSIGNMENT REQUEST to the UTRAN.	*/
											/* Move to RAB SETUP STATE.													*/
											rab_setup_f = OPC_FALSE;
												
											/* SERVICE REQUEST procedure successful. Send SERVICE ACCEPT.				*/
											pkptr = op_pk_create_fmt ("umts_gmm_service_accept");
											op_pk_nfd_set (pkptr, "message_id", UmtsC_Gmm_Service_Accept);
											op_pk_nfd_set (pkptr, "pro_dis", UmtsC_GMM);
				
											/* Create and populate the ICI that will be carried along with the			*/
											/* signaling packet.														*/
											pdu_iciptr = op_ici_create ("umts_control_pkt_ici");
											op_ici_attr_set (pdu_iciptr, "src_imsi", ptmsi);
											op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
											op_ici_attr_set (pdu_iciptr, "qos", qos_type);
											op_pk_ici_set (pkptr, pdu_iciptr);
				
											/* Set the flag that indicates that we have sent a service accept to the UE	*/
											/* and waiting for a response from RNC for the RAB assignment triggered by	*/
											/* UE's service request.													*/
											ue_profile [attached_ue_id]->pdp_profile [qos_type].awaiting_rab = OPC_TRUE;
				
											/* Send the packet to UE via serving UTRAN node.							*/
											umts_cn_sig_msg_queue (pkptr, ue_profile [attached_ue_id], qos_type);
											
											/* If this is node is running IP and this is not a CN node, inform the GGSN	*/
											/* about this event.														*/
											if (ip_module)
												{
												/* Inform to GGSN that a tunnel has been re-activated.							*/
												umts_sgsn_gtp_tunnel_non_standby (ue_profile [attached_ue_id]->pdp_profile [qos_type].pdp_addr, qos_type);
												}
											}
										}
									}
								}
							else
								{
								/* Temporarily set these flags to return to WAIT STATE.	 These flags will be reset to   */
								/* -1 in the WAIT STATE.																*/
								rab_setup_f = OPC_TRUE; 
				
								/* This is an ltrace debug message.                                                     */
								if (ltrace_active)
									{
									if (ue_profile [attached_ue_id]->pdp_profile [qos_type].locked)
										sprintf (str1, "SGSN: Received SERVICE REQUEST for a locked profile (imsi=%d, qos=%d).", ptmsi, qos_type);
									else
										sprintf (str1, "SGSN: Received SERVICE REQUEST while TRABAssgt running for imsi=%d, qos=%d.", ptmsi, qos_type);
									op_prg_odb_print_minor (str1, "Discarding the request.", OPC_NIL);
									}
								}
							}
						}
					else
						{
						/* Temporarily set these flags to return to WAIT STATE.	 These flags will be reset to -1 in the */
						/* WAIT STATE.																					*/
						rab_setup_f = OPC_TRUE; 
				
						/* This is an ltrace debug message.                                                             */
						if (ltrace_active)
							{
							sprintf (str1, "SGSN: Received more than 1 SERVICE REQUEST message for imsi=%d, qos=%d.", ptmsi, qos_type);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (SERVICE REQ) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "SERVICE REQ", "umts_sgsn [SERVICE REQ exit execs]")


			/** state (SERVICE REQ) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_sgsn [SERVICE REQ trans conditions]", state5_trans_conds)
			FSM_INIT_COND (RAB)
			FSM_TEST_COND (CONN_M && !PDP_C && !RAB)
			FSM_TEST_COND (CONN_M && PDP_C && !RAB)
			FSM_TEST_LOGIC ("SERVICE REQ")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "RAB", "", "SERVICE REQ", "WAIT", "tr_154", "umts_sgsn [SERVICE REQ -> WAIT : RAB / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "CONN_M && !PDP_C && !RAB", "", "SERVICE REQ", "PDP ACTIVATE", "tr_156", "umts_sgsn [SERVICE REQ -> PDP ACTIVATE : CONN_M && !PDP_C && !RAB / ]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "CONN_M && PDP_C && !RAB", "", "SERVICE REQ", "RAB SETUP", "tr_158", "umts_sgsn [SERVICE REQ -> RAB SETUP : CONN_M && PDP_C && !RAB / ]")
				}
				/*---------------------------------------------------------*/



			/** state (PAGING) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "PAGING", state6_enter_exec, "umts_sgsn [PAGING enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [PAGING enter execs]", state6_enter_exec)
				{
				/* Paging is only used to request establishment of PS connection (UE in idle mode) or	*/
				/* prompt mobile to re-attach if necessary due to network failure.	If PDP context and  */
				/* RAB are established for destinator, send data directly to destination.  If PDP is    */
				/* not establish, activate PDP context. If PDP context is active but RAB is not setup,  */
				/* setup RAB. If destinator is not GPRS attach, discard packets.			            */
				
				/* Normally, packets would first go through	 GGSN (not modeled separately). If no PDP   */
				/* context exists, GGSN sends PDU notification to SGSN.  On receipt of PDU              */
				/* notification, SGSN sends PDU noti... response to GGSN and Request PDP context        */
				/* activation to UE.  Here, SGSN checks for PDP context	and sends request PDP context   */
				/* activation to UE directly if no PDP context exists.                                  */
				
				/* First check whether the packet has arrived from outside network (higher layer) or	*/
				/* UMTS network (lower layer).															*/
				if ((type == OPC_INTRPT_STRM && strm == FROM_HIGHER_LAYER) || type == OPC_INTRPT_SELF || type == OPC_INTRPT_REMOTE)
					{
					/* Packet is a higher layer packet. Check whether it is an IP packet. Non-IP data	*/
					/* packets are queued in this module to model their network delay. Hence, they		*/
					/* don't arrive with stream interrupts, but self interrupts are delivered to		*/
					/* indicate that they can be dequeued from the buffer.								*/
					if (type == OPC_INTRPT_STRM || mt == GTP_REQUEST)
						{
						/* A higher layer packet can come from GTP. Check that case.					*/
						if (mt != GTP_REQUEST)
							{
							/* We received an IP packet. Obtain type of service information from IP 	*/
							/* header and determine the UMTS traffic class based on this information. 	*/
							ip_req_iciptr = op_intrpt_ici ();
							op_pk_nfd_access (pkptr, "fields", &ip_header_fields_ptr);
							ip_tos = ip_header_fields_ptr->tos;
							
							/* Get the destination address of the packet to the IP address of the next 	*/
							/* hop.																		*/
							if (op_ici_attr_get_ptr (ip_req_iciptr, "next_addr", (void**) &inet_next_addr_ptr) == OPC_COMPCODE_FAILURE)
								{
								umts_cn_sim_end ("Unable to get IP address of next hop from ICI.", "", "");
								}
							dest_addr = inet_ipv4_address_get (*inet_next_addr_ptr);
						
							qos_type			= 0;
							logical_ch_info_ptr = OPC_NIL;
							
							/* Currently CN node does not forward IP-broadcast or IP-multicast packets 	*/
							/* to the UEs. Make sure the destination address is not a broadcast or 		*/
							/* multicast address.														*/
							if ((ip_address_is_broadcast (dest_addr, ip_default_smask_create (dest_addr)) == OPC_TRUE) || (ip_address_is_multicast (dest_addr) == OPC_TRUE))
								forward_packet = OPC_FALSE;
							else
								{
								/* Set the flag that will make the packet to be sent to the lower layer.*/
								forward_packet = OPC_TRUE;
							
								/* Determine the P-TMSI adderss of the destination from topology table.	*/
								ptmsi = umts_cn_ptmsi_from_ip_addr_obtain (dest_addr);
						
								/* Use destination UE to determine which logical channel to use.		*/
								for (ue_index = 0; ue_index < global_ue_count; ue_index++)
									{
									tmp_imsi = global_ue_imsi_array [ue_index];
									if (tmp_imsi == ((int)ptmsi))
										break;
									}
								if (ue_index >= global_ue_count)
									{
									/* This shouldn't happen...											*/
									qos_type = 0;
									}
								else
									{
									qos_type = umts_logical_ch_qos_get (ue_index, ip_tos, &logical_ch_info_ptr);
									if (qos_type == -2)
										{
										/* DES Log Entry: ToS does not map to any logical channel.  Dropping packet. */
										
										qos_type = 0;
										}
									}
								
								/* Create an ICI that will travel with this data packet until its		*/
								/* destination.															*/
								pdu_iciptr = op_ici_create ("umts_data_pkt_ici");
						
								/* Fill the fields of the new ICI with the information we retrieved 	*/
								/* from IP	request ICI.												*/
								op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
								op_ici_attr_set (pdu_iciptr, "qos",       qos_type);
								op_ici_attr_set (pdu_iciptr, "logical_ch_ptr",  logical_ch_info_ptr);
				
								/* IP packets are always handled as data packets.						*/
								op_ici_attr_set (pdu_iciptr, "message_type", DATA);
						
								/* Store the current time and packet creation time in the ICI for		*/
								/* statistical purposes.												*/
								op_ici_attr_set (pdu_iciptr, "timestamp0", op_pk_creation_time_get (pkptr));
								op_ici_attr_set (pdu_iciptr, "timestamp2", current_time);
						
								/* Create a PDCP (GTP-U) packet using which we will send the data we	*/
								/* received from higher layer to the lower layer and encapsulate the 	*/
								/* data.																*/
								pdu_pkptr = op_pk_create_fmt ("umts_pdcp_pdu");
								op_pk_nfd_set (pdu_pkptr, "PDCP_SDU", pkptr);
				
								pk_info = (UmtsT_Packet_Information *) op_prg_mem_alloc (sizeof (UmtsT_Packet_Information));
								pk_info->dest_imsi = ptmsi;
								pk_info->qos = qos_type;
								pk_info->logical_ch_ptr = logical_ch_info_ptr;
								op_pk_nfd_set (pdu_pkptr, "model_info", pk_info, op_prg_mem_copy_create, op_prg_mem_free, sizeof (UmtsT_Packet_Information));
				
								/* Associate the ICI with our PDU.										*/
								op_pk_ici_set (pdu_pkptr, pdu_iciptr);
							
								/* Make the temporary variable, which is used in the rest of the code,	*/
								/* point the new packet.												*/
								pkptr = pdu_pkptr;
								}
							
							/* Destroy the accompanying ICI if necessary.								*/
							ip_rte_arp_req_ici_destroy (ip_req_iciptr);
							}
						else
							{
							/*A GTP message has been received. Find the UE's ptmsi address from its 	*/
							/* own IP address.															*/
							dest_addr	= ue_addr;			
				
							/* Determine the P-TMSI adderss of the destination from topology table.		*/
							ptmsi = umts_cn_ptmsi_from_ip_addr_obtain (dest_addr);
										
							/* Set the flag that will make the packet to be sent to the lower layer.	*/
							forward_packet = OPC_TRUE;
							}
						}
					else 
						{
						/* Network delay for a non-IP data packet has elapsed. Dequeue the packet,		*/
						/* which is at the tail of the queue, and access its ICI.						*/
						pkptr = op_subq_pk_remove (nt_delay_subq, OPC_QPOS_TAIL);
						pdu_iciptr = op_pk_ici_get (pkptr);
						
						/* All non-IP data packets are forwarded.										*/
						forward_packet = OPC_TRUE;
						
						/* Retrieve information from ICI about the received packet.						*/
						op_ici_attr_get (pdu_iciptr, "dest_imsi",       &dest_addr);
						op_ici_attr_get (pdu_iciptr, "src_pdp_address", &pdp_addr);
						op_ici_attr_get (pdu_iciptr, "qos",             &qos_type);
						op_ici_attr_get (pdu_iciptr, "timestamp2",		&time_stamp);
					
						/* Record the delay between the radio access network and core network.			*/
						op_stat_write (cn_to_cn_delay[qos_type], (op_sim_time() - time_stamp));
				
						/* Reset the timestamp2 in the ici to compute the delay from core network (CN)	*/
						/* to the radio access network (RAN) at the UTRAN.								*/
						op_ici_attr_set (pdu_iciptr, "timestamp2", op_sim_time ());		
						
						/* Determine the P-TMSI address of the destination. If the source PDP address	*/
						/* is set then this is an IP packet and the destination address is in the form	*/
						/* of an IP address. Hence, we need to resolve the destination P-TMSI from our	*/
						/* topology table using this IP address.				   						*/
						if (pdp_addr == UMTSC_UNSET_PDP_ADDR)
							ptmsi = dest_addr;
						else
							{
							ptmsi = umts_cn_ptmsi_from_ip_addr_obtain (dest_addr);
						
							/* Also overwrite the destination information in the ICI since right now we	*/
							/* also know the P-TMSI address of the destination.							*/
							op_ici_attr_set (pdu_iciptr, "dest_imsi", ptmsi);
							}
						}
				
					/* Retrieve UE's record to access the necessary information for further processing.	*/
					if (forward_packet == OPC_TRUE)
						{
						imsi_index     = oms_aa_address_find (imsi_addr_pool_hdl, ptmsi);
						attached_ue_id = attached_ue_index_array [imsi_index];
						
						if (imsi_index >= 0 && attached_ue_id >= 0)
				            ue_profile_ptr = ue_profile [attached_ue_id];
						else
							ue_profile_ptr = OPC_NIL;
				                        
						/* Check if the QoS of the current UE is locked. If it is the the packet cannot */
						/* be forwarded but destroyed.													*/
						if (ue_profile_ptr != OPC_NIL && ue_profile_ptr->pdp_profile[qos_type].locked == OPC_TRUE)
							forward_packet = OPC_FALSE;
				
						}
					else
						ue_profile_ptr = OPC_NIL;
					
					/* Send the packet to lower layer if we could resolve its destination address and	*/
					/* if the destination UE is attached.												*/
					if (forward_packet == OPC_TRUE && ue_profile_ptr != OPC_NIL)
						{
						/* Check if PDP context/RAB are setup or RAB release procedure in progress		*/
						pdp_profile_ptr = &(ue_profile_ptr->pdp_profile[qos_type]);
						if ((pdp_profile_ptr->pdp_state == UmtsC_Active) && (pdp_profile_ptr->rab_setup_f_attr == OPC_TRUE) &&
							(!op_ev_valid (pdp_profile_ptr->trab_assgt_evh)))
							{
							/* In release 1, a channel can be used by several users if already set for	*/
							/* the same quality of service. For example, UE0 and UE1 have a channel		*/
							/* setup for QoS0. UE2 wants to start a QoS0 session with UE1. Traffic from	*/
							/* UE0 and UE2 will be multiplexed to reach UE1. The channel will never be	*/
							/* declared busy.															*/
							pdp_profile_ptr->gtp_snd++;
							pdp_profile_ptr->pdcp_snd++;
							umts_cn_pk_send_delayed (pkptr, ue_profile_ptr);
							}
						else
							{
							/* Print ltrace statement when the SGSN receives packets during the RAB		*/
							/* release procedure and needs to buffers these packets.					*/
							if ((pdp_profile_ptr->pdp_state == UmtsC_Active) && (pdp_profile_ptr->rab_setup_f_attr == OPC_TRUE))
								{
								/* This is an ltrace debug statement.									*/
								if (ltrace_active)
									{
									sprintf (str1, "SGSN: Receives packets during the RAB release procedure. Timer Tinactivity may be too small (UE%d: qos=%d, t=%f).", ptmsi, qos_type, current_time);
									op_prg_odb_print_minor (str1, OPC_NIL);
									}
								}
							
							/* Queue packet per Destination UE and per QoS. Will be sent once PDP and	*/
							/* RAB are established. Cannot insert more than the maximum buffer size.    */
							/* If the buffer is full, the packet is dropped. If a GTP message was 		*/
							/* received from the GTP module, then no packet is going to be queued.		*/
							if (mt != GTP_REQUEST)
								{
								if ((op_subq_pk_insert (attached_ue_id * UMTSC_NUM_QOS_CLASSES + qos_type, pkptr, OPC_QPOS_TAIL) == OPC_QINS_OK))
									{
									/* Transfer delay is only known once the PDP context is activated. 	*/
									/* On receipt of the activate PDP context, the transfer delay is 	*/
									/* modified	from -1 to the value indicated in the QoS requested.	*/
									/* Transfer delay is only used for conversational and streaming 	*/
									/* traffic classes. For interactive and background traffic classes,	*/
									/* transfer	delay is set to 65535. Only discard packets on the SGSN	*/
									/* buffer queue	based on the transfer delay variable.				*/
									if ((pdp_profile_ptr->qos.transfer_delay != -1) &&
										(pdp_profile_ptr->qos.transfer_delay != 65535))
										{
										/* Check if there is currently a timer running on this queue.	*/
										/* If not, start the holding timer based on transfer delay.		*/
										if (!op_ev_valid (pdp_profile_ptr->hold_time_evh))
											{
											/* Convert transfer delay from milliseconds to seconds.		*/
											transfer_delay = pdp_profile_ptr->qos.transfer_delay / 1000.0;
											
											/* Start the holding timer for the oldest packet on queue.	*/
											pdp_profile_ptr->hold_time_evh = op_intrpt_schedule_self (current_time + transfer_delay, 
										    	UmtsC_Cn_Hold_Timer + ue_profile_ptr->attached_ue_id + (qos_type << MASK_ID_BITS));
											}
										}
									}
								else
									{
									/* Drop the packet when the buffer is full at the SGSN. Currently,	*/
									/* the	size of the buffers at the SGSN is set to infinity.			*/
									op_ici_destroy (op_pk_ici_get (pkptr));
									op_pk_destroy (pkptr);
									}
								}
				
							/* Check State of UE. If IDLE, page.  If CONNECTED, setup PDP and RAB as	*/
							/* required.																*/
							if (ue_profile_ptr->ms_status_f == CONNECTED)
								{
								if (pdp_profile_ptr->pdp_state == UmtsC_Inactive)
									{
									/* Check if REQUEST PDP CONTEXT ACTIVATE message have been sent	    */
									/* already. If timer T3385 not expired yet, simply buffer packet.	*/
									if ((!op_ev_valid (pdp_profile_ptr->t3385_evh)) &&
										(!op_ev_valid (pdp_profile_ptr->trab_assgt_evh)))
										{
										/* Check if this request was sent more than the maximum allowed	*/
										/* times on timer expiry.										*/
										if (pdp_profile_ptr->retry_count < max_nb_retry_on_timer_expiry)
											{
											/* This is an ltrace debug statement.                       */
											if (ltrace_active)
												{
												sprintf (str1, "SGSN: Send REQUEST PDP CONTEXT ACTIVATE message to UE%d (qos=%d, t=%f).", ptmsi, qos_type, current_time);
												op_prg_odb_print_minor (str1, OPC_NIL);
												}
										
											/* Send REQUEST PDP CONTEXT ACTIVATION to destination UE    */
											umts_cn_req_pdp_act_send (ptmsi, qos_type, ue_profile_ptr, current_time);
											}
										else
											{
											/* This is an ltrace debug statement.                       */
											if (ltrace_active)
												{
												sprintf (str1, "SGSN: REQUEST PDP CONTEXT ACTIVATE message was sent more than allowed max_retry;");
												sprintf (str2, "no action taken in release 1.");
												op_prg_odb_print_minor (str1, str2, OPC_NIL);
												}
											}
										}
									}
								else
									{
									/* If PDP Context already setup. RAB not setup yet. Check if		*/
									/* RAB ASSGT REQUEST message have already been sent to UTRAN by 	*/
									/* checking if TRABAssgt valid or not. If timer	TRABAssgt valid,    */
									/* wait until expiry of timer before sending RAB ASSIGNMENT REQUEST */
									/* again to UTRAN.													*/
									if (!op_ev_valid (pdp_profile_ptr->trab_assgt_evh))
										{
										/* Resend the RAB ASSIGNMENT REQUEST message any number of time	*/
										/* if there is still packets in the buffer.						*/
				
										/* This is an ltrace debug statement.                           */
										if (ltrace_active)
											{
											sprintf (str1, "SGSN: PDP context already setup; send RAB Assignment Request to UTRAN");
											sprintf (str2, "to setup RAB for UE%d.", ptmsi);
											op_prg_odb_print_minor (str1, str2, OPC_NIL);
											}
				
										/* Send RAB ASSIGNMENT REQUEST to UTRAN serving to UE.			*/
										umts_cn_rab_assgt_req_send (ptmsi, qos_type, current_time, OPC_FALSE);
										}
									}
								}
							}	 
						}
					else
						{
						/* Destroy the packet since we are not forwarding it.							*/
						op_pk_destroy (pkptr);
						}
					}
				else
					{
					/* We received a packet from lower layer. Forward it to higher layer. If it is		*/
					/* a packet containing an IP packet, then just forward the IP packet.				*/
					op_ici_attr_get (pdu_iciptr, "src_imsi",        &ptmsi);
					op_ici_attr_get (pdu_iciptr, "qos",             &qos_type);
					op_ici_attr_get (pdu_iciptr, "src_pdp_address", &pdp_addr);
					op_ici_attr_get (pdu_iciptr, "timestamp2", &time_stamp);
					
					/* Determine the internal ID of the UE that sent the packet.						*/
					attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
				
					ue_profile [attached_ue_id]->pdp_profile [qos_type].pdcp_snu++;
					ue_profile [attached_ue_id]->pdp_profile [qos_type].gtp_snu++;
				
					/* Record the delay between the radio access network and core network.				*/
					op_stat_write (ran_to_cn_delay [qos_type], (op_sim_time() - time_stamp));
					op_stat_write (ran_to_cn_delay_per_atm [(UMTSC_NUM_QOS_CLASSES * (strm - 1) + qos_type)], (op_sim_time() - time_stamp));
				
					/* Reset the timestamp2 in the ici to compute the delay from core network (CN)		*/
					/* to CN when applicable.															*/
					op_ici_attr_set (pdu_iciptr, "timestamp2", op_sim_time ());
					
					if (pdp_addr == UMTSC_UNSET_PDP_ADDR)
						/* We are handling a data packet that does not contain an IP packet. Hence		*/
						/* buffer it internally to model the Internet delay instead of forwarding		*/
						/* to the IP layer.																*/
						umts_cn_network_packet_buffer (pkptr);
					else
						{
						/* Lower layer packet contains encapsulated IP packet. Just send this			*/
						/* packet to the higher layer, which is IP.										*/
						op_pk_nfd_get (pkptr, "PDCP_SDU", &s_pkptr);
						op_pk_destroy (pkptr);
						op_pk_send_delayed (s_pkptr, TO_HIGHER_LAYER, proc_time);
						
						/* Also destroy the ICI that was associated with the lower layer packet.		*/
						op_ici_destroy (pdu_iciptr);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (PAGING) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "PAGING", "umts_sgsn [PAGING exit execs]")


			/** state (PAGING) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "PAGING", "WAIT", "tr_147", "umts_sgsn [PAGING -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (PDP MODIFY) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "PDP MODIFY", state7_enter_exec, "umts_sgsn [PDP MODIFY enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [PDP MODIFY enter execs]", state7_enter_exec)
				{
				if (type == OPC_INTRPT_STRM)
					{
					if (mt == UmtsC_Ranap_RAB_Modification_Request)
						{
						/* Identify the UE for which we will send MODIFY PDP CONTEXT REQUEST to.	*/
						op_ici_attr_get (pdu_iciptr, "src_imsi", &ptmsi);
						attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
						
						/* Store the handle to UEs record in a temporary variable for quick access.	*/
						ue_profile_ptr = ue_profile [attached_ue_id];
						
						/* Check if PDP context is setup for this UE                            	*/
						op_ici_attr_get (pdu_iciptr, "qos",	&qos_type);
						op_pk_nfd_get (pkptr, "RAB_id",		&rab_id);
						op_pk_nfd_get (pkptr, "requested_RAB_parameters", &tv_QoS_neg_profile_ptr);
						
						/* Store the handle to PDP record in a temporary variable for quick access.	*/
						pdp_profile_ptr = &(ue_profile_ptr->pdp_profile[qos_type]);
						
						/* Copy the RAB parameters for future usage.								*/
						qos_neg_profile_ptr = (UmtsT_Qos_Negotiation_Profile *) op_prg_mem_copy_create (tv_QoS_neg_profile_ptr, sizeof(UmtsT_Qos_Negotiation_Profile));
						
						/* Free the memory of original RAB parameters.								*/
						op_prg_mem_free (tv_QoS_neg_profile_ptr);
						
						/* This is an ltrace debug statement.                                       */
						if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
							{
							sprintf (str1, "SGSN: Just received RAB MODIFY REQUEST from UTRAN (UE%d, QoS=%d).", ptmsi, qos_type);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
				
						/* Destroy the response packet and its ICI.									*/
						op_ici_destroy (pdu_iciptr);
						op_pk_destroy (pkptr);
				
						/* Only if this RAB is already setup and there is no MODIFY PDP CONTEXT 	*/
						/* process in progress should we initate a MODIFY PDP CONTEXT process. 		*/
						/* Otherwise, disregard the request. 										*/
						if (ue_profile_ptr->pdp_profile[qos_type].rab_id == rab_id &&
							!op_ev_valid (pdp_profile_ptr->t3386_evh))
							{
							/* Send a MODIFY PDP CONTEXT REQUEST message to MS.						*/			
							umts_cn_pdp_mod_req_send (ptmsi, qos_type, qos_neg_profile_ptr, current_time);
							}
						else
							{
							/* Received a RAB MODIFIY REQUEST for a nonexisting RAB.				*/
							if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
								{
								sprintf (str1, "SGSN just received RAB MODIFY REQUEST with PTMSI%d", ptmsi);
								sprintf (str2, "and QOS%d for which dose not exist.", qos_type);
								op_prg_odb_print_minor (str1, str2,
										"A likely cause of this scenario: The RAB has been released",
										"but the RNC still keeps a record.",
										OPC_NIL);
								}
				
							/* Write a log message to report this situation.						*/
							umts_cn_modify_nonexisting_pdp_log_write ();
							}
						}
					else if (mt == UmtsC_Gsm_Modify_PDP_Accept_From_UE)
						{
						/* Identify the UE for which we received the MODIFY PDP CONTEXT ACCEPT 		*/
						/* response from UTRAN.														*/
						op_ici_attr_get (pdu_iciptr, "src_imsi", &ptmsi);
						attached_ue_id = attached_ue_index_array [oms_aa_address_find (imsi_addr_pool_hdl, ptmsi)];
						
						/* Store the handle to UEs record in a temporary variable for quick access.	*/
						ue_profile_ptr = ue_profile [attached_ue_id];		
						
						/* Check if PDP context is setup for this UE                            	*/
						op_ici_attr_get (pdu_iciptr, "qos",	&qos_type);
				
						/* Store the handle to PDP record in a temporary variable for quick access.	*/
						pdp_profile_ptr = &(ue_profile_ptr->pdp_profile[qos_type]);
						
						/* This is an ltrace debug statement.                                       */
						if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
							{
							sprintf (str1, "SGSN: Just received MODIFY PDP CONTEXT ACCEPT from UTRAN (UE%d, QoS=%d).", ptmsi, qos_type);
							op_prg_odb_print_minor (str1, OPC_NIL);
							}
						
						/* Destroy the response packet and its ICI.									*/
						op_ici_destroy (pdu_iciptr);
						op_pk_destroy (pkptr);	
						
						/* Stop timer T3386 if required 											*/
						if (op_ev_valid (pdp_profile_ptr->t3386_evh))
							{
							/* Cancel the timer T3386 when timer is still running.					*/
							op_ev_cancel (pdp_profile_ptr->t3386_evh);		
							
							/* Destroy the request packet. The retry timer will also be reset.		*/
							umts_sgsn_mod_pdp_req_copy_destroy (pdp_profile_ptr);
							}
						}	
					}
				else if (type == OPC_INTRPT_SELF)
					{
					if (T3386_EXP)
						{
						/* Timer T3386 just expired. Resend MODIFY PDP CONTEXT REQUEST.				*/
							
						/* Extract UE and QoS information from the interrupt code.					*/
						attached_ue_id = code & UE_ID_MASK;
						qos_type = (code & QOS_MASK) >> MASK_ID_BITS;
										
						/* Retrieve PDP profile for quick access.									*/
						pdp_profile_ptr = &(ue_profile [attached_ue_id]->pdp_profile [qos_type]);
										
						/* Check the retry count and make sure that we don't exceed the maximum 	*/
						/* number of retransmissions.												*/
						if (pdp_profile_ptr->mod_pdp_retry_count < max_nb_retry_on_timer_expiry)
							{
							/* Increment the retry count.											*/
							pdp_profile_ptr->mod_pdp_retry_count++;
								
							/* Perform the retransmission.											*/
							copy_pkptr = umts_sgsn_packet_and_ici_copy (pdp_profile_ptr->mod_pdp_req_pkptr);
							umts_cn_sig_msg_queue (copy_pkptr, ue_profile [attached_ue_id], qos_type);
								
							/* Schedule the timer of the retransmission.							*/
							pdp_profile_ptr->t3386_evh = op_intrpt_schedule_self (current_time + t3386, code);
								
							/* Print an ltrace debug statement if enabled.							*/
							if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
								{
								sprintf (str1, "SGSN: Retry sending the MODIFY PDP CONTEXT REQUEST to UE%d at", ue_profile [attached_ue_id]->imsi);
								sprintf (str2, "expiry of timer T3386 (t=%f, mod_pdp_retry_count=%d).", current_time, pdp_profile_ptr->mod_pdp_retry_count);
								op_prg_odb_print_minor (str1, str2, OPC_NIL);
								}
							}
						else
							{
							/* The procedure that handles the case when T3386 expires but the 		*/
							/* number of retry exceeded the maximum number of retransmission has 	*/
							/* not been modeled yet. SGSN will release the RAB.						*/			
							if (pdp_profile_ptr->mod_pdp_req_pkptr != OPC_NIL)
								{	
								/* If the RAB is valid, a RAB Assignment request (RELEASE) is sent	*/
								/* to the UTRAN to release this RAB since we failed to modify it.	*/
								if (pdp_profile_ptr->rab_setup_f_attr == OPC_TRUE &&
									pdp_profile_ptr->rab_id != -1)
									{
									pdu_iciptr = op_pk_ici_get (pdp_profile_ptr->mod_pdp_req_pkptr);
									op_ici_attr_get (pdu_iciptr, "src_imsi", &ptmsi);
									op_ici_attr_get (pdu_iciptr, "qos",	&qos_type);
							
									/* Upon failure to modify a RAB, send a RAB Assignment Request 	*/
									/* of type "Released" to UTRAN serving to UE.					*/
									umts_cn_rab_assgt_req_release (ptmsi, qos_type, pdp_profile_ptr->rab_id, UmtsC_T3386_Expity, current_time);
							
									/* Set the corresponding GTP tunnel to standby state.			*/
									if (ip_module)
										{
										/* Inform GTP that the tunnel has been deactivated 			*/
										/* (standby). From now on all traffic comming through this 	*/
										/* tunnel will not be forwarded to the RNC (this RAB is 	*/
										/* under release procedure so no data packets should be 	*/
										/* forwarded from this point).								*/
										umts_sgsn_gtp_tunnel_standby (pdp_profile_ptr->pdp_addr, qos_type);									
										}
									}
				
								/* Destroy the request packet. The retry timer will also be reset.	*/
								umts_sgsn_mod_pdp_req_copy_destroy (pdp_profile_ptr);
								}
							
							/* Print an ltrace debug statement if enabled.							*/
							if (ltrace_active || op_prg_odb_ltrace_active ("umts_rab"))
								{
								sprintf (str1, "SGSN: Timer T3386 just expired and number of retry exceeded allowable value;");
								sprintf (str2, "Destroy the packet and send RAB Assignment Request (RELEASE) to the RNC.");
								op_prg_odb_print_minor (str1, str2, OPC_NIL);
								}
							}				
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (PDP MODIFY) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "PDP MODIFY", "umts_sgsn [PDP MODIFY exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [PDP MODIFY exit execs]", state7_exit_exec)
				{
				/* On receipt of RAB MODIFY REQUEST, if a PDP context   */
				/* already exists, send MODIFY PDP CONTEXT REQUEST to   */
				/* MS and start the timer T3386.					    */
				/* 														*/
				/* On receipt of MODIFY PDP CONTEXT ACCEPT from MS,    	*/
				/* update PDP context profile and send RAB ASSIGNMENT  	*/
				/* REQUSET to UTRAN.								   	*/
				/* 														*/
				/* On the 1st, 2nd, 3rd and 4th expiry of timer T3386, 	*/
				/* retransmit MODIFY PDP CONTEXT REQUEST to MS. On the 	*/
				/* 5th expiry, abandon the effort and continue to use  	*/
				/* the old PDP context.								   	*/
				}
				FSM_PROFILE_SECTION_OUT (state7_exit_exec)


			/** state (PDP MODIFY) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_sgsn [PDP MODIFY trans conditions]", state7_trans_conds)
			FSM_INIT_COND (PDP_MODIFY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("PDP MODIFY")
			FSM_PROFILE_SECTION_OUT (state7_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "PDP_MODIFY", "", "PDP MODIFY", "RAB SETUP", "tr_165", "umts_sgsn [PDP MODIFY -> RAB SETUP : PDP_MODIFY / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "PDP MODIFY", "WAIT", "tr_116", "umts_sgsn [PDP MODIFY -> WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (DETACH) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "DETACH", state8_enter_exec, "umts_sgsn [DETACH enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [DETACH enter execs]", state8_enter_exec)
				{
				/* On receipt of DETACH REQUEST from UE, clear	*/
				/* UE context profile and reset the attach		*/
				/* status. The detach procedure is not modeled	*/
				/* in Release-1 of UMTS suite.					*/
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (DETACH) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "DETACH", "umts_sgsn [DETACH exit execs]")


			/** state (DETACH) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "DETACH", "WAIT", "tr_123", "umts_sgsn [DETACH -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (INIT2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (9, "INIT2", state9_enter_exec, "umts_sgsn [INIT2 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [INIT2 enter execs]", state9_enter_exec)
				{
				/* Schedule a self interrupt to complete initialization.				   	*/
				op_intrpt_schedule_self (op_sim_time (), INIT_CODE);
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"umts_sgsn")


			/** state (INIT2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "INIT2", "umts_sgsn [INIT2 exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [INIT2 exit execs]", state9_exit_exec)
				{
				/* If this SGSN is runnning below IP, then discover the SGSN interface	*/
				/*  address.															*/
				if (ip_module)
					{
					/* Get the IP address of the loopback interface. Loopback address	*/
					/* is used to identify this SGSN node.								*/
					sgsn_iface_ip_addr = (IpT_Address) umts_sgsn_virtual_template_ip_addr_get ();
					
					/* Get the GTP module information and store it in the corresponding */
					/* state variables.													*/
					umts_gtp_support_module_info_get (&gtp_layer_objid, &gtp_layer_input_strm, &gtp_layer_output_strm);
					
					/* Get the ToS to QoS map.											*/
					umts_sgsn_tos_to_qos_discovery ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (INIT2) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "INIT2", "WAIT", "tr_96", "umts_sgsn [INIT2 -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_before_ip1) enter executives **/
			FSM_STATE_ENTER_UNFORCED (10, "init_before_ip1", state10_enter_exec, "umts_sgsn [init_before_ip1 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [init_before_ip1 enter execs]", state10_enter_exec)
				{
				/* Create a self interrupt. We are waiting for IP to initialize its interface table and addresses.	*/
				op_intrpt_schedule_self (op_sim_time (), INIT_CODE);
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (21,"umts_sgsn")


			/** state (init_before_ip1) exit executives **/
			FSM_STATE_EXIT_UNFORCED (10, "init_before_ip1", "umts_sgsn [init_before_ip1 exit execs]")


			/** state (init_before_ip1) transition processing **/
			FSM_TRANSIT_FORCE (11, state11_enter_exec, ;, "default", "", "init_before_ip1", "init_before_ip2", "tr_164", "umts_sgsn [init_before_ip1 -> init_before_ip2 : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_before_ip2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (11, "init_before_ip2", state11_enter_exec, "umts_sgsn [init_before_ip2 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [init_before_ip2 enter execs]", state11_enter_exec)
				{
				/* Create a self interrupt. We are waiting for IP to initialize its interface table and addresses.	*/
				op_intrpt_schedule_self (op_sim_time (), INIT_CODE);
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (23,"umts_sgsn")


			/** state (init_before_ip2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (11, "init_before_ip2", "umts_sgsn [init_before_ip2 exit execs]")


			/** state (init_before_ip2) transition processing **/
			FSM_TRANSIT_FORCE (12, state12_enter_exec, ;, "default", "", "init_before_ip2", "init_before_ip3", "tr_166", "umts_sgsn [init_before_ip2 -> init_before_ip3 : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_before_ip3) enter executives **/
			FSM_STATE_ENTER_UNFORCED (12, "init_before_ip3", state12_enter_exec, "umts_sgsn [init_before_ip3 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_sgsn [init_before_ip3 enter execs]", state12_enter_exec)
				{
				/* Create a self interrupt. We are waiting for IP to initialize its interface table and addresses.	*/
				op_intrpt_schedule_self (op_sim_time (), INIT_CODE);
				}
				FSM_PROFILE_SECTION_OUT (state12_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (25,"umts_sgsn")


			/** state (init_before_ip3) exit executives **/
			FSM_STATE_EXIT_UNFORCED (12, "init_before_ip3", "umts_sgsn [init_before_ip3 exit execs]")


			/** state (init_before_ip3) transition processing **/
			FSM_TRANSIT_FORCE (9, state9_enter_exec, ;, "default", "", "init_before_ip3", "INIT2", "tr_167", "umts_sgsn [init_before_ip3 -> INIT2 : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"umts_sgsn")
		}
	}




void
_op_umts_sgsn_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_umts_sgsn_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		if (op_prg_odb_ltrace_active ("ue_list"))
			umts_cn_ue_attached_list_dump ();
									  
		if (op_prg_odb_ltrace_active ("hlr_table"))							  
			umts_sgsn_hlr_table_print (hlr_dbase_hash_table);
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_umts_sgsn_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_umts_sgsn_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_umts_sgsn_svar function. */
#undef pkptr_arvl_f
#undef pdp_context_f
#undef rab_setup_f
#undef self_id
#undef node_id
#undef subnet_id
#undef discovered_proc_records_lptr
#undef ip_module_objid
#undef ip_strm_objid
#undef process_record_hdl
#undef my_cn_id
#undef ue_profile
#undef ms_status
#undef t3350
#undef t3385
#undef trab_assgt
#undef proc_time
#undef count_service_request
#undef max_nb_retry_on_timer_expiry
#undef imsi_addr_pool_hdl
#undef fast_ip_addr_table_hdl
#undef ltrace_active
#undef tot_nb_req_queued
#undef tot_nb_req_granted
#undef tot_nb_req_released
#undef nb_req_queued
#undef nb_req_granted
#undef nb_req_released
#undef ran_to_cn_delay
#undef cn_to_cn_delay
#undef ran_to_cn_delay_per_atm
#undef attached_ue_index_array
#undef max_imsi_count
#undef nt_delay_subq
#undef nt_delay_dist_hdl
#undef attached_ue_count
#undef log_handle
#undef my_name
#undef debug_mode
#undef sgsn_iface_ip_addr
#undef ip_module
#undef gsn_id
#undef sgsn_enable
#undef max_pdp_tunnels
#undef pdp_tunnels_count
#undef ggsn_gtp_proc_handle
#undef pdp_tunnels_local_count
#undef gtp_layer_input_strm
#undef gtp_layer_output_strm
#undef gtp_layer_objid
#undef t3386
#undef tot_nb_req_negotiated
#undef tot_nb_req_renegotiated
#undef tot_nb_req_rejected
#undef nb_req_negotiated
#undef nb_req_renegotiated
#undef nb_req_rejected
#undef pf_curr_req_renegotiated
#undef pf_curr_req_renegotiated_qos
#undef local_pdp_mod_delay
#undef count_curr_rab_req
#undef count_tot_curr_rab_req

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_umts_sgsn_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_umts_sgsn_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (umts_sgsn)",
		sizeof (umts_sgsn_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_umts_sgsn_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	umts_sgsn_state * ptr;
	FIN_MT (_op_umts_sgsn_alloc (obtype))

	ptr = (umts_sgsn_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "umts_sgsn [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_umts_sgsn_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	umts_sgsn_state		*prs_ptr;

	FIN_MT (_op_umts_sgsn_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (umts_sgsn_state *)gen_ptr;

	if (strcmp ("pkptr_arvl_f" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pkptr_arvl_f);
		FOUT
		}
	if (strcmp ("pdp_context_f" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pdp_context_f);
		FOUT
		}
	if (strcmp ("rab_setup_f" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rab_setup_f);
		FOUT
		}
	if (strcmp ("self_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->self_id);
		FOUT
		}
	if (strcmp ("node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_id);
		FOUT
		}
	if (strcmp ("subnet_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->subnet_id);
		FOUT
		}
	if (strcmp ("discovered_proc_records_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->discovered_proc_records_lptr);
		FOUT
		}
	if (strcmp ("ip_module_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_module_objid);
		FOUT
		}
	if (strcmp ("ip_strm_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_strm_objid);
		FOUT
		}
	if (strcmp ("process_record_hdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->process_record_hdl);
		FOUT
		}
	if (strcmp ("my_cn_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_cn_id);
		FOUT
		}
	if (strcmp ("ue_profile" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ue_profile);
		FOUT
		}
	if (strcmp ("ms_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ms_status);
		FOUT
		}
	if (strcmp ("t3350" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->t3350);
		FOUT
		}
	if (strcmp ("t3385" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->t3385);
		FOUT
		}
	if (strcmp ("trab_assgt" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->trab_assgt);
		FOUT
		}
	if (strcmp ("proc_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->proc_time);
		FOUT
		}
	if (strcmp ("count_service_request" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->count_service_request);
		FOUT
		}
	if (strcmp ("max_nb_retry_on_timer_expiry" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_nb_retry_on_timer_expiry);
		FOUT
		}
	if (strcmp ("imsi_addr_pool_hdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->imsi_addr_pool_hdl);
		FOUT
		}
	if (strcmp ("fast_ip_addr_table_hdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->fast_ip_addr_table_hdl);
		FOUT
		}
	if (strcmp ("ltrace_active" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ltrace_active);
		FOUT
		}
	if (strcmp ("tot_nb_req_queued" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tot_nb_req_queued);
		FOUT
		}
	if (strcmp ("tot_nb_req_granted" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tot_nb_req_granted);
		FOUT
		}
	if (strcmp ("tot_nb_req_released" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tot_nb_req_released);
		FOUT
		}
	if (strcmp ("nb_req_queued" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->nb_req_queued);
		FOUT
		}
	if (strcmp ("nb_req_granted" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->nb_req_granted);
		FOUT
		}
	if (strcmp ("nb_req_released" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->nb_req_released);
		FOUT
		}
	if (strcmp ("ran_to_cn_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->ran_to_cn_delay);
		FOUT
		}
	if (strcmp ("cn_to_cn_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->cn_to_cn_delay);
		FOUT
		}
	if (strcmp ("ran_to_cn_delay_per_atm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->ran_to_cn_delay_per_atm);
		FOUT
		}
	if (strcmp ("attached_ue_index_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->attached_ue_index_array);
		FOUT
		}
	if (strcmp ("max_imsi_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_imsi_count);
		FOUT
		}
	if (strcmp ("nt_delay_subq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nt_delay_subq);
		FOUT
		}
	if (strcmp ("nt_delay_dist_hdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nt_delay_dist_hdl);
		FOUT
		}
	if (strcmp ("attached_ue_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->attached_ue_count);
		FOUT
		}
	if (strcmp ("log_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->log_handle);
		FOUT
		}
	if (strcmp ("my_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->my_name);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("sgsn_iface_ip_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sgsn_iface_ip_addr);
		FOUT
		}
	if (strcmp ("ip_module" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_module);
		FOUT
		}
	if (strcmp ("gsn_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gsn_id);
		FOUT
		}
	if (strcmp ("sgsn_enable" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sgsn_enable);
		FOUT
		}
	if (strcmp ("max_pdp_tunnels" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_pdp_tunnels);
		FOUT
		}
	if (strcmp ("pdp_tunnels_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pdp_tunnels_count);
		FOUT
		}
	if (strcmp ("ggsn_gtp_proc_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ggsn_gtp_proc_handle);
		FOUT
		}
	if (strcmp ("pdp_tunnels_local_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pdp_tunnels_local_count);
		FOUT
		}
	if (strcmp ("gtp_layer_input_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_layer_input_strm);
		FOUT
		}
	if (strcmp ("gtp_layer_output_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_layer_output_strm);
		FOUT
		}
	if (strcmp ("gtp_layer_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_layer_objid);
		FOUT
		}
	if (strcmp ("t3386" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->t3386);
		FOUT
		}
	if (strcmp ("tot_nb_req_negotiated" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tot_nb_req_negotiated);
		FOUT
		}
	if (strcmp ("tot_nb_req_renegotiated" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tot_nb_req_renegotiated);
		FOUT
		}
	if (strcmp ("tot_nb_req_rejected" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tot_nb_req_rejected);
		FOUT
		}
	if (strcmp ("nb_req_negotiated" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->nb_req_negotiated);
		FOUT
		}
	if (strcmp ("nb_req_renegotiated" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->nb_req_renegotiated);
		FOUT
		}
	if (strcmp ("nb_req_rejected" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->nb_req_rejected);
		FOUT
		}
	if (strcmp ("pf_curr_req_renegotiated" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pf_curr_req_renegotiated);
		FOUT
		}
	if (strcmp ("pf_curr_req_renegotiated_qos" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pf_curr_req_renegotiated_qos);
		FOUT
		}
	if (strcmp ("local_pdp_mod_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_pdp_mod_delay);
		FOUT
		}
	if (strcmp ("count_curr_rab_req" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->count_curr_rab_req);
		FOUT
		}
	if (strcmp ("count_tot_curr_rab_req" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->count_tot_curr_rab_req);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

