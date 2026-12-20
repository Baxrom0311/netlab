/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tcp_v3.h (14629 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* tcp_v3.h 							 */
/* Definitions for the TCP example model */

/****************************************/
/*		  Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	  3400 International Drive,  N.W.	*/
/*		 Washington, D.C., U.S.A.		*/
/*		   All Rights Reserved.			*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_TCP_H_INCLUDED_
#define _TCP_H_INCLUDED_

#include "tcp_api_v3.h"
#include "oms_dt.h"

#if defined (__cplusplus)
extern "C" {
#endif

/***** Constants *****/

/* Stream indices for interface to network layer. 	*/
#define TCPC_INSTRM_NETWORK					0
#define TCPC_OUTSTRM_NETWORK				0

/* Values for status of TCP configuration */
#define TCPC_OPTION_STATUS_ENABLED			1
#define TCPC_OPTION_STATUS_DISABLED			0
#define TCPC_OPTION_STATUS_PASSIVE			2

/* TCP event codes */
#define TCPC_EV_NONE						0
#define TCPC_EV_OPEN_ACTIVE					1
#define TCPC_EV_OPEN_PASSIVE				2
#define TCPC_EV_SEND						3
#define TCPC_EV_RECEIVE						4
#define TCPC_EV_CLOSE						5
#define TCPC_EV_ABORT						6
#define TCPC_EV_SEG_ARRIVAL					7
#define TCPC_EV_RCV_SYN						8
#define TCPC_EV_RCV_SYN_ACK					9
#define TCPC_EV_RCV_ACK_OF_SYN				10
#define TCPC_EV_RCV_FIN						11
#define TCPC_EV_RCV_ACK_OF_FIN				12
#define TCPC_EV_RCV_FIN_ACK_OF_FIN			13
#define TCPC_EV_TIMEOUT_TIME_WAIT			17
#define TCPC_EV_PASSIVE_RESET				18
#define TCPC_EV_ABORT_NO_RST				19
#define TCPC_EV_RCV_SYN_TAO					20
#define TCPC_EV_RCV_SYN_TAO_FIN				21
#define TCPC_EV_CLOSE_TAO					22
#define TCPC_EV_RCV_FIN_ACK_OF_SYN			23
#define TCPC_EV_SEND_CLOSE					24

/* Code indicating that a connection is notifying	*/
/* the manager of a status change.			*/
#define TCPC_COMMAND_STATUS_IND				10

/* Flag values: Constants that can be combined using logical OR (|)	*/
/* to indicate what TCP control flags apply to a segment.  For		*/
/* instance, TCPC_FLAG_SYN | TCPC_FLAG_ACK is the notation for both	*/
/* SYN and ACK control bits set.									*/
#define TCPC_FLAG_NONE		0x00
#define TCPC_FLAG_FIN		0x01
#define TCPC_FLAG_SYN		0x02
#define TCPC_FLAG_RST		0x04
#define TCPC_FLAG_PSH		0x08
#define TCPC_FLAG_ACK		0x10
#define TCPC_FLAG_URG		0x20

/* The following two flags are added as part of specification in RFC-3168	*/
/* for support explicit congestion notification (ECN). The TCP mechanism	*/
/* negotiating ECN-Capability uses the ECN-Echo (ECE) flag in the header.	*/
/* The CWR flag is used to enable the TCP receiver to determine when to		*/
/* stop setting the ECN-Echo flag.											*/
#define TCPC_FLAG_ECE		0x40
#define TCPC_FLAG_CWR		0x80

/* Macro used to denote that mss was set to "Auto-assigned" 	*/
/* and has not yet been resolved.								*/
/* A value of INT_MAX is not allowed in the attributes. A value */
/* of -1 is not appropriate because MSS is stored in an unsigned*/
/* integer. Hence this large number is being used.				*/	
#define	TCPC_MSS_AUTO_ASSIGNED		2147483000

/* Macro for uninitialized stream.								*/
/* This is used to distinguish between TCP passive sessions 	*/
/* due to passive reset from regular sessions.					*/
#define TCPC_UNINIT_STREAM			-1

/***** Typedefs *****/
/* Enumeration type to represent the scheme used to generate    */
/* dataless acknowledgments.                                    */
typedef enum
    {
    TcpC_Purely_Timer_Based,
    TcpC_Segment_And_Timer_Based
	} TcpT_Delayed_Ack_Scheme;

/* Enumeration type to represent different flavors of TCP	*/
/* supporting Fast Recovery and/or Fast Retransmit.			*/
typedef enum
    {
    TcpC_Flavor_Basic,
    TcpC_Flavor_Tahoe,
    TcpC_Flavor_Reno,
	TcpC_Flavor_New_Reno
    } TcpT_Flavor;

/* Enumeration Type to represent fast recovery process.	*/
typedef enum
    {
	TcpC_Fast_Recovery_None,
	TcpC_Fast_Recovery_Reno,
	TcpC_Fast_Recovery_New_Reno
	} TcpT_Fast_Recovery;

/* Enumeration type for Packet Send Threshold attribute.	*/
typedef enum
	{
	TcpC_Byte_Boundary	= OPC_TRUE,
	TcpC_MSS_Boundary	= OPC_FALSE
	} TcpT_Packet_Send_Threshold;

/* Enumeration type for TCP Architectures.	*/
typedef enum
	{
	TcpC_Architecture_None = 0,
	TcpC_Architecture_Windows,
	TcpC_Architecture_Solaris
	} TcpT_Architecture;

/* Emumerated type for the version field in the				*/
/* tcp_command_v3 and tcp_command_v4 Ici formats.			*/
typedef enum TcpT_Ici_Version
	{
	TcpC_Ici_Version_Ip = 3,
	TcpC_Ici_Version_Inet = 4
	} TcpT_Ici_Version;

/* Enumeration for Nagle algorithm support	*/
typedef enum
	{
	TcpC_Nagle_Disabled,
	TcpC_Nagle_Enabled_RFC,
	TcpC_Nagle_Enabled_Optimized
	} TcpT_Nagle;

/* The following macros are indicators of the ECN	*/
/* capability of a TCP socket process.				*/
#define	TcpC_Ecn_Not_Supported	0x00
#define	TcpC_Ecn_Supported 		0x01
#define	TcpC_Ecn_Send_ECE 		0x02
#define	TcpC_Ecn_ECE_Rcvd	 	0x04
#define	TcpC_Ecn_Send_CWR 		0x08
#define	TcpC_Ecn_CWR_Sent 		0x10
#define	TcpC_Ecn_CWR_Rcvd 		0x20

/* Define "Auto Compute" symbolic value for Initial */
/* sequence number.                                 */
#define TCPC_ISS_AUTO_COMPUTE  -1

/* TcpT_Seq: Sequence Number 			*/
typedef unsigned int TcpT_Seq;

/* TcpT_Flag: Control bit status 		*/
typedef unsigned int TcpT_Flag;

/* TcpT_Size: Number of bytes 			*/
typedef unsigned int TcpT_Size;

/* TcpT_Conn_Stats : Connection-based statistics maintained	*/
/* by every TCP connection process.							*/
typedef struct
	{
	/* the following stats are recorded by the manager process.	*/
	Stathandle			load_bytes_stathandle;
	Stathandle			load_packets_stathandle;
	Stathandle			load_bytes_sec_stathandle;
	Stathandle			load_packets_sec_stathandle;

	/* The following stats are recorded by the individual	*/
	/* connection processes.								*/
	Stathandle			ete_delay_stathandle;
	Stathandle			seg_ete_delay_stathandle;
	Stathandle			rcv_seg_seq_no_stathandle;
	Stathandle			rcv_seg_ack_no_stathandle;
	Stathandle			sent_seg_seq_no_stathandle;
	Stathandle			sent_seg_ack_no_stathandle;
	Stathandle			cwnd_size_stathandle;
	Stathandle			mean_seg_rtt_stathandle;
	Stathandle			mean_seg_rtt_dev_stathandle;
	Stathandle			thruput_bytes_stathandle;
	Stathandle			thruput_bytes_sec_stathandle;
	Stathandle			thruput_packets_stathandle;
	Stathandle			thruput_packets_sec_stathandle;
	Stathandle			remote_rcv_win_stathandle;
	Stathandle			rto_stathandle;
	Stathandle			in_flight_data_stathandle;
	Stathandle			sacked_data_stathandle;
	Stathandle			nagle_delay_stathandle;
	Stathandle			snd_wnd_delay_stathandle;
	Stathandle			cwnd_delay_stathandle;
	Stathandle			retrans_count_stathandle;
	} TcpT_Conn_Stats;

/* Timestamp information.	*/
typedef struct
	{
	unsigned int	ts_recent;		/* Latest received timestamp.	*/
	TcpT_Seq		last_ack_sent;	/* Last ACK field sent.			*/
	} TcpT_Option_TS;

/* Structure for storing ip_encap_req_v6 Ici information.			*/
typedef struct TcpT_Ip_Encap_Req_Ici_Info
	{
	Ici*			ip_encap_req_ici_ptr;
	InetT_Address	dest_addr;
	InetT_Address	src_addr;
	} TcpT_Ip_Encap_Req_Ici_Info;

/* TcpT_Tcb : Transmission Control Block 	*/
typedef struct
	{
	/* Application and connection identification information. */
	TcpT_Conn_Id		conn_id;
	Objid				app_objid;
	int					strm_index;
	char				state_name [16];
	int					type_of_service;
	Boolean				inet_support;

	/* Socket information. 			*/
	TcpT_Port			local_port;
	TcpT_Port			rem_port;
	InetT_Address		local_addr;
	InetT_Address		rem_addr;

	/* ECN Status. This field gets updated when	*/
	/* both sides have negotiated ECN support.	*/ 
	int					ecn_status;

	/* Handle of connection process. 	*/
	Prohandle			conn_pro;		/* Process handle of the connection process.	*/
	OmsT_Dt_Handle		dt_handle;		/* Dispatch table handle for assigning keys.	*/
	OmsT_Dt_Key			local_key;		/* Fast lookup ID for local connection process	*/
	OmsT_Dt_Key			remote_key;		/* Fast lookup ID for remote connection process	*/

	/* LAN-object related information.	*/
	LlmT_Lan_Handle		lan_handle;		/* LAN Handle, if the node is a LAN object.	*/
	int					lan_server_id;	/* Server identifier within the LAN.		*/

	/* Statistics maintained by a TCP process.	*/
	TcpT_Conn_Stats*	tcp_conn_stat_ptr;

	/* Routing instance to which this connection belongs. May be passed by higher layer.	*/
	int					routing_instance;
	} TcpT_Tcb;

/* Structure defining the common "TCP Parameters" which will be passed to 	*/
/* individual TCP connection along with the TCB information.				*/
typedef struct
	{
	int						max_seg_size;			/* Maximum size of the TCP segment		*/
	int						rcv_buff_size;			/* Maximum RCV_BUFF size				*/
	double					rcv_buff_thresh;		/* Threshold at which RCV_BUFF content	*/
													/* would be transferred to socker buffer*/
	double					maximum_ack_delay;		/* Time TCP waits before generating ACK	*/
	TcpT_Delayed_Ack_Scheme	delayed_ack_scheme;		/* Clock Based or Segment/Clock based.	*/
	int						ack_frequency;			/* The maximum number of received 		*/
													/* segments before an ACK is sent.		*/
	int						slow_start_initial_count; /* Number of segments that will be used	*/
													/* as the inital congestion window upon	*/
													/* TCP's slow-start.					*/
	Boolean					fast_retransmit_flag;	/* Enable or disable Fast Retransmit	*/
	TcpT_Fast_Recovery		fast_recovery_mode;		/* Enable or disable Fast Recovery      */
	int						ecn_capability;			/* Enable or Disable ECN Capability.	*/
	int						window_scaling_flag;	/* Enable or disable Window Scaling		*/
	int						sack_options_flag;		/* Enable or disable SACK options		*/
	TcpT_Nagle				nagle_flag; 			/* Enable or disable Nagle algorithm.	*/
	Boolean					karns_algorithm_flag;	/* Enable or disable Karns algorithm	*/
	int						timestamp_flag;			/* Specifies whether Timestamp is used.	*/
	int						timestamp_clock;		/* Specifies the Timestamp clock.		*/
	int                     init_seq_num;           /* Initial sequence number.             */
	int						mode;					/* Attempts based or time based.		*/
	int						max_conn_attempts;		/* No of Retries made by TCP before 	*/
													/* giving up during connection estab.	*/
	int						max_data_attempts;		/* No of Retries made by TCP before 	*/
													/* giving up during data transfer.		*/
	double					max_conn_interval;		/* Maximum time for which TCP will try	*/
													/* establishing connection.				*/
	double					max_data_interval;		/* Maximum time for which TCP will try	*/
													/* sending data.						*/
	double					initial_rto;			/* Initial value of retransmit timeout	*/	
	double					min_rto;				/* Minimum value of retransmit timeout  */ 
	double					max_rto;				/* Maximum value of retransmit timeout  */
	double					gain_in_rtt;			/* Gain to update Round Trip Time 		*/
	double					dev_gain;				/* Gain to update mean Round Trip Time  */
	double					rtt_dev_coeff;			/* Coefficient to find the effect of 	*/
													/* mean devaition on calcuated rto.		*/
	double					timer_granularity;		/* Smallest scale of the TCP timer.		*/	
	double					persistence_timeout;
	TcpT_Packet_Send_Threshold	seg_snd_thresh;		/* Packet sent threshold attribute.		*/	

	Stathandle              num_conn_rst_sent_stathandle; /* Number of connections aborted  */
	                                                /* by TCP.                              */
	Stathandle              num_conn_rst_rcvd_stathandle; /* Number of RST segments         */
	                                                /* received at the node.                */
	Stathandle	            active_conn_handle;     /* Number of active connections on a 	*/
													/* node.								*/
	Boolean                 node_failed;			/* Indicates whether the node 			*/
													/* surrounding the TCP process has 		*/
													/* failed.           					*/
	int                     fr_dup_ack_thresh;      /* The number of duplicate ACKs        	*/
	                                                /* triggering fast retransmit.          */
	TcpT_Architecture		rcv_buff_adj;			/* TCP architecture.					*/
	Boolean					tcp_piggyback_fin;		/* Allow sending FINs with data packet.	*/
	Boolean					tcp_accelerated_open;	/* Enable TCP Accelerated Open [TAO].	*/
	PrgT_String_Hash_Table*	cache_CC_CCsent_ptr;	/* To support TAO.						*/
	int						CCgen;					/* To support TAO.						*/
	} TcpT_Conn_Parameters;

/* Data structure to be passed to tcp connection process at the time of its creation	*/
/* Includes both the "TCP Parameters" structure and TCB structure.						*/
typedef struct
	{
	TcpT_Tcb*				tcb_info_ptr;
	TcpT_Conn_Parameters*	tcp_conn_params_ptr;
	} TcpT_Ptc_Mem;

/* TcpT_Event : Event record 			*/
typedef struct
	{
	int				event;
	Packet*			pk_ptr;
	int				num_pks;
	TcpT_Flag		flags;
	int				congestion_experienced;
	} TcpT_Event;

typedef struct
	{
	int				tcp_conn_id;
	int				tcp_local_port;
	int				tcp_rem_port;
	InetT_Address	tcp_rem_addr;
	char			tcp_rem_addr_str [IPC_ADDR_STR_LEN];
	double			start_time;
	double			end_time;
	} TcpT_Diag;

/***** Function Prototypes *****/

void	tcp_notification_log_init (void);
void	tcp_max_ack_zero_log_write (void);
void	tcp_retransmissions_log_write (void);
void	tcp_retransmissions_log_write (void);
void	tcp_ack_unsent_log_write (void);
void	tcp_no_stream_log_write (void);
void	tcp_local_port_log_write (int local_port, int rem_port, const char* rem_addr_str);
void	tcp_dup_spec_log_write (int local_port, int rem_port, const char* rem_addr_str);
void	tcp_open_existing_log_write (int conn_id);
void	tcp_open_failed_log_write (void);
void	tcp_no_rem_addr_log_write (void);
void	tcp_invalid_conn_log_write (int conn_id, const char* command);
void	tcp_rst_rcvd_log_write (void);
void	tcp_invalid_ack_rcvd_log_write (void);
void	tcp_unexpected_syn_log_write (int local_port, int rem_port, const char* rem_addr_str);
void	tcp_unexpected_seg_log_write (int local_port, int rem_port, const char* rem_addr_str);
void	tcp_unknown_ind_log_write (int conn_id);
void	tcp_rcvbuff_truncate_log_write (int orig_rec_buf, int new_rcv_buf);
void 	tcp_reno_without_tahoe_log_write (void);
void 	tcp_sack_without_frfr_log_write (void);
void	tcp_max_number_sess_reached_log_write (int configured_number);
void    tcp_max_retransmit_limit_reached_log_write (char msg_string [64]);
void    tcp_possible_data_transfer_slow_down_log_write (int rcv_buf, int mss, double thresh);
void    tcp_send_buffer_size_exceeded_log_write (void);
void	tcp_rcv_wnd_low_log_add (TcpT_Tcb* tcb_ptr, int rcv_buf, int mss);
void	tcp_rcv_wnd_low_log_write (void* PRG_ARG_UNUSED (state_ptr), int PRG_ARG_UNUSED (code));


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _TCP_H_INCLUDED_ */

