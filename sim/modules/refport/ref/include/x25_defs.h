/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/x25_defs.h (12092 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of cloud_encap, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* x25_defs.h */
/* Global definitions for the X.25 process models */

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef X25_DEFS
#define X25_DEFS

#if defined (__cplusplus)
extern "C" {
#endif

/* Packet type codes [Table 17] */

#define X25C_PT_INCOMING_CALL			0013
#define X25C_PT_CALL_REQUEST			0013
#define X25C_PT_CALL_CONNECTED			0017
#define X25C_PT_CALL_ACCEPTED			0017
#define X25C_PT_CLEAR_INDICATION		0023
#define X25C_PT_CLEAR_REQUEST			0023
#define X25C_PT_CLEAR_CONFIRM			0027

#define X25C_PT_DATA					0000
#define X25C_PT_INTERRUPT				0043
#define X25C_PT_INT_CONFIRM				0047

#define X25C_PT_RR						0001
#define X25C_PT_RNR						0005
#define X25C_PT_REJ						0011
#define X25C_PT_RESET_INDICATION		0033
#define X25C_PT_RESET_REQUEST			0033
#define X25C_PT_RESET_CONFIRM			0037

#define X25C_PT_RESTART_INDICATION		0373
#define X25C_PT_RESTART_REQUEST			0373
#define X25C_PT_RESTART_CONFIRM			0377

#define X25C_PT_DIAGNOSTIC				0361

#define X25C_PT_REGIST_REQUEST			0363
#define X25C_PT_REGIST_CONFIRM			0367

#define X25C_PT_ERROR					(-3)	/* bad format; used by model (not in X.25) */
#define X25C_PT_DTE_ADDR				(-5)	/* DTE address; used by model (not in X.25) */

/* Packet type classes (returned by x25_type_class()) */

#define X25C_TC_UNKNOWN			0
#define X25C_TC_SETUP			1
#define X25C_TC_CLEAR			2
#define X25C_TC_DATA_INTRPT		3
#define X25C_TC_FLOW_CTL		4
#define X25C_TC_RESET			5
#define X25C_TC_RESTART			6
#define X25C_TC_DIAGNOSTIC		7
#define X25C_TC_REGIST			8

/* Masks and shift counts used for decoding DATA and flow ctl "type" fields */

#define X25C_MASK_DATA			0x0001 			/* mask to test for type == DATA			*/
#define X25C_MASK_FLOW			0x00FF			/* mask to test for type == RR, RNR, REJ	*/

#define X25C_MASK_SEND			0x00FE			/* mask to extract send sequence number		*/
#define X25C_MASK_M_BIT			0x0100			/* mask to extract M bit					*/
#define X25C_MASK_RCV			0xFE00			/* mask to extract receive sequence number	*/

#define X25C_SHIFT_SEND			1
#define X25C_SHIFT_M_BIT		8
#define X25C_SHIFT_RCV			9


/* Event codes for X.25 processes */

#define X25C_EV_IGNORE			0

#define X25C_EV_CALL_REQ		1
#define X25C_EV_INC_CALL		2
#define X25C_EV_CALL_ACC		3
#define X25C_EV_CALL_CONN		4

#define X25C_EV_CLR_REQ			5
#define X25C_EV_CLR_IND			6
#define X25C_EV_CLR_CONF		7

#define X25C_EV_RESET_REQ		8
#define X25C_EV_RESET_IND		9
#define X25C_EV_RESET_CONF		10

#define X25C_EV_RESTART_REQ		11
#define X25C_EV_RESTART_IND		12
#define X25C_EV_RESTART_CONF	13


/* Event macros used in state diagram */

#define CALL_REQ		(event == X25C_EV_CALL_REQ)
#define INC_CALL		(event == X25C_EV_INC_CALL)
#define CALL_ACC		(event == X25C_EV_CALL_ACC)
#define CALL_CONN		(event == X25C_EV_CALL_CONN)

#define CLR_REQ			(event == X25C_EV_CLR_REQ)
#define CLR_IND			(event == X25C_EV_CLR_IND)
#define CLR_CONF		(event == X25C_EV_CLR_CONF)

#define RESET_REQ		(event == X25C_EV_RESET_REQ)
#define RESET_IND		(event == X25C_EV_RESET_IND)
#define RESET_CONF		(event == X25C_EV_RESET_CONF)

#define RESTART_REQ		(event == X25C_EV_RESTART_REQ)
#define RESTART_IND		(event == X25C_EV_RESTART_IND)
#define RESTART_CONF	(event == X25C_EV_RESTART_CONF)


/* This applies to all the following sets of codes */

#define X25C_DTE_ORIGINATED_FLAG		0200

/* Clearing cause codes in clear indication packet [Table 20] */

#define X25C_CC_DTE_ORIGINATED			0000

#define X25C_CC_NUMBER_BUSY				0001
#define X25C_CC_OUT_OF_ORDER			0011
#define X25C_CC_REM_PROC_ERROR			0021
#define X25C_CC_REV_CHARGE_NS			0031
#define X25C_CC_INCOMPAT_DEST			0041
#define X25C_CC_FAST_SELECT_NS			0051
#define X25C_CC_SHIP_ABSENT				0061

#define X25C_CC_INVALID_FAC_REQ			0003
#define X25C_CC_ACCESS_BARRED			0013
#define X25C_CC_LOC_PROC_ERROR			0023

#define X25C_CC_NETWK_CONGESTION		0005
#define X25C_CC_NOT_OBTAINABLE			0015
#define X25C_CC_RPOA_OUT_OF_ORDER		0025


/* Resetting cause codes in reset indication packet [Table 21] */

#define X25C_RC_DTE_ORIGINATED			0000

#define X25C_RC_OUT_OF_ORDER			0001
#define X25C_RC_REM_PROC_ERROR			0003
#define X25C_RC_LOC_PROC_ERROR			0005
#define X25C_RC_NETWK_CONGESTION		0007
#define X25C_RC_REMOTE_DTE_UP			0011
#define X25C_RC_NETWK_UP				0017
#define X25C_RC_INCOMPAT_DEST			0021
#define X25C_RC_NETWK_OUT_OF_ORDER		0035


/* Restarting cause codes in restart indication packet [Table 22] */

#define X25C_RR_DTE_ORIGINATED			0000

#define X25C_RR_LOC_PROC_ERROR			0001
#define X25C_RR_NETWK_CONGESTION		0003
#define X25C_RR_NETWK_UP				0007
#define X25C_RR_REGIST_CONFIRM			0177


/* Facility codes [Table 29] */

#define X25C_FC_FLOW_CTL_PACKET_SZ		0102
#define X25C_FC_FLOW_CTL_WINDOW_SZ		0103
#define X25C_FC_THRUPUT_CLASS			0002
#define X25C_FC_CUG_SEL_BASIC			0003
#define X25C_FC_CUG_SEL_EXTENDED		0107
#define X25C_FC_CUGOA_SEL_BASIC			0011
#define X25C_FC_CUG0A_SEL_EXTENDED		0110
#define X25C_FC_BILAT_CUG_SEL			0101
#define X25C_FC_REVERSE_CHARGING		0001
#define X25C_FC_FAST_SELECT				0001
#define X25C_FC_NUI_SEL					0306
#define X25C_FC_CHG_INFO_REQ			0004
#define X25C_FC_CHG_INFO_MON_UNIT		0305
#define X25C_FC_CHG_INFO_SEG_CNT		0302
#define X25C_FC_CHG_INFO_CALL_DUR		0301
#define X25C_FC_RPOA_SEL_BASIC			0104
#define X25C_FC_RPOA_SEL_EXTENDED		0304
#define X25C_FC_CALL_DEFLECT			0321
#define X25C_FC_CALL_DEFL_NOTIF			0303
#define X25C_FC_LINE_ADDR_MOD_NOTIF		0010
#define X25C_FC_TRANSIT_DELAY_SEL		0111
#define X25C_FC_MARKER					0000
#define X25C_FC_RESERVED				0377


/* Packet field indexes */

#define X25C_PFI_CLR_CAUSE				3
#define X25C_PFI_CLR_DIAG_CODE			4

#define X25C_PFI_DIAG_CODE				3
#define X25C_PFI_DIAG_EXPLAN			4

#define X25C_PFI_INT_DATA				3

#define X25C_PFI_SETUP_SRC_ADDR			3
#define X25C_PFI_SETUP_DEST_ADDR		4
#define X25C_PFI_SETUP_FACILITIES		5
#define X25C_PFI_SETUP_USER_DATA		6
#define X25C_PFI_SETUP_LOC_APP_NAME		7
#define X25C_PFI_SETUP_REM_APP_NAME		8

#define X25C_PFI_DATA_USER_DATA			3

/* These are sent in an unformatted packet of size zero. */
#define X25C_PFI_DTE_ADDR_COUNT			0
#define X25C_PFI_DTE_ADDR_ARRAY			1

/* Channel types */

#define X25C_CH_PERMANENT		0
#define X25C_CH_INCOMING		1
#define X25C_CH_TWO_WAY			2
#define X25C_CH_OUTGOING		3


/* Other macros */

#define INC(x)		(x) = ((x) + 1) % modulus

#define X25C_GROUP_SIZE			256
#define X25C_NUM_GROUPS			16
#define X25C_MAX_CHANNELS		(X25C_GROUP_SIZE * X25C_NUM_GROUPS)

#define X25C_MASK_LCHAN			0x00FF
#define X25C_MASK_GROUP			0x0F00
#define X25C_SHIFT_LCHAN		0
#define X25C_SHIFT_GROUP		8

#define X25C_GFI_FMT_MASK		0x03
#define X25C_GFI_RESERVED		0x00
#define X25C_GFI_MOD_8			0x01
#define X25C_GFI_MOD_128		0x02
#define X25C_GFI_EXTENSION		0x03

#define X25C_GFI_D_BIT			0x04		/* call setup and data packets only */
#define X25C_GFI_Q_BIT			0x08		/* data packets only */
#define X25C_GFI_A_BIT			0x08		/* call setup and clear packets only */

#define X25_GFI_BASE			(modulus == 128 ? X25C_GFI_MOD_128 : X25C_GFI_MOD_8)

#define X25_DIAG_HEADER(p)		(((p)->format << 20) | ((p)->channel << 8) | (p)->type)
#define X25_DIAG_CHAN(c)		((X25_GFI_BASE << 12) | (c))

#define X25_SEQ_NUM_SIZE		(modulus == 128 ? 7 : 3)


/* Misc. data types */

typedef char* 	 X25T_Address;			/* type of address string */
typedef int	 X25T_Facilities;		/* type of facilities string */

/* These values used to allocate objects for window packet buffer and 	*/
/* associated window flags. 											*/
extern Pmohandle		X25I_Winbuf_8_Pmh;
extern Pmohandle		X25I_Winbuf_128_Pmh;
extern Pmohandle		X25I_Winflags_8_Pmh;
extern Pmohandle		X25I_Winflags_128_Pmh;

#define X25C_ADDRESS_LENGTH			(sizeof (int) * 8)
#define X25C_FACILITIES_LENGTH		(sizeof (X25T_Facilities) * 8)

/* Decoded packet format structure */

 typedef struct
	{
	Packet *	packet;				/* the original X.25 packet received, before decoding */
	int			length;				/* received length of packet */
	int			format;				/* GFI field of packet */
	int			channel;			/* Channel num: bits 8-11 = group, 0-7 = channel */
	int			type;				/* Packet type */
	union
		{							/* Additional data: */
		struct
			{
			Packet *	user_data;
			} interrupt;				/* Interrupt packets only */
		struct
			{
			int			rcv_seq;
			int			send_seq;
			int			m_bit;
			} data;						/* DATA packets only */
		struct
			{
			int			rcv_seq;		/* Flow ctl packets only */
			} flow_ctl;
		struct
			{
			int			cause;
			int			code;
			} clear;					/* CLEAR, RESET packets only */
		struct
			{
			X25T_Address	orig_addr;
			X25T_Address	dest_addr;
			char*		loc_app_name;
		        char*		rem_app_name;
		        X25T_Facilities	facil;
			Packet *		user_data;
			} setup;					/* CALL packets only */
		} u;
	} X25T_PkInfo;


/* Channel data structure and function declarations */

typedef struct
	{
	int				number;			/* The channel number */
	Prohandle		process;		/* OPNET data structure for this channel's process */
	X25T_Address	local_addr;		/* X.25 address of local DTE for this channel */
	X25T_Address	remote_addr;	/* X.25 address of remote DTE for this channel */
    char*			loc_app_name;   /* The application name of the local address. */
    char*			rem_app_name;   /* The application name of the remote address. */
	int				data_link;		/* Index of input & output streams to/from data link */
	int				application;	/* Index of input & output streams to/from application */
	char			permanent;		/* Flag indicating this is a permanent channel */
	} X25T_Channel;

typedef X25T_Channel **X25T_Chan_Grp;

/* Buffered data packet info structure */

typedef struct
	{
	Packet *	packet;				/* The data packet itself */
	int			frag_size;			/* The logical size of this packet (may be less than */
									/* the real size if fragmentation has occurred) */
	int			format;				/* Format field for this packet (contains D & Q bits) */
	int			tag;				/* ID to use when reporting receipt confirmation */
	char		more_bit;			/* True = M bit was set on this packet (DCE only) */
	} X25T_Data_Packet;


/***** Dynamic Address Resolution. *****/
typedef struct
	{
	X25T_Address	address;
	Boolean		type;
	Objid		module_id;
	} Addr_Info;

#define ADDR_STATIC		 0
#define ADDR_DYNAMIC		-1
#define REGISTRATION 		 1
#define GET_LIST		 0
#define MAX_STRING 		256

/***** X25 RTE Typedefs *****/
typedef struct
        {
        X25T_Address	dce_address;
        X25T_Address	dte_address;
        Objid		dce_objid;
        } X25T_Addr_Map_Info;

/* Function declarations */
void				x25_pk_decode (Packet* pkptr, X25T_PkInfo* pkiptr);
void				x25_pk_send_local (int stream, int channel, int format, int pktype, ...);
void				x25_pk_send_diag (int stream, int format, int code, int explan, int explan_len);
X25T_Data_Packet*	x25_dp_create (Packet* pkptr, int log_size, int format, int confirm_tag, int more_flag);
int					x25_format_valid (int format);
void				x25_pk_format_error (int stream, X25T_PkInfo* pkiptr, int format);
int					x25_type_class (int ptype);
int					x25_between (int a, int b, int c);
X25T_Address		x25_str_to_addr (char* addr_str);
X25T_Channel*		x25_channel_create (X25T_Chan_Grp root [], int chan_num);
X25T_Channel*		x25_channel_get (X25T_Chan_Grp root [], int chan_num);
void				x25_channel_free (X25T_Chan_Grp root [], int chan_num);
X25T_Channel* 		x25_channel_lookup (X25T_Chan_Grp root [], X25T_Address local_addr, X25T_Address remote_addr, const char* loc_app_name, const char* rem_app_name);
void				x25_address_resolve (Objid module_id, const char * attr_name);
List*				x25_address_mapping_list (void);
Objid				x25_objid_from_addr (X25T_Address addr_name);
void				x25_fatal_error (const char* message);
void				x25_error (const char* message);
void				x25_warning (const char* message);
void				x25_dte_trace_msg (const char* message);
void				x25_dce_trace_msg (const char* message);
void				x25_funcs_trace_msg (const char* message);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* !defined (X25_DEFS) */

