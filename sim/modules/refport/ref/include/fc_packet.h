/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/fc_packet.h (6727 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of fc_mac, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** fc_supp.h				               **/
/** Header file for Fibre Channel Packet Format **/



/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_FC_PACKET_H_INCLUDED_
#define _FC_PACKET_H_INCLUDED_

/** Include directives.							**/

#if defined (__cplusplus)
extern "C" {
#endif



/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*		     ENUMERATED TYPE    	       */		
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

/* Most of the enums declared are not used anywhere now but for the */
/* extensibility of the code, they are defined                      */
typedef enum
    {
	Fc_PktC_R_CTL_Type_Device_Data = 0,  /* App data -- field used */
	Fc_PktC_R_CTL_Type_Link_Data,
	Fc_PktC_R_CTL_Type_Extended_Link_Data,
	Fc_PktC_R_CTL_Type_Basic_Link_Data,
	Fc_PktC_R_CTL_Type_Link_Control      /* Control Frame -- field used */
    } Fc_PktT_R_CTL_Type;


/** NOTE: Not all of the values defined in the following 4 enums **/
/** are used at present. Some of the functionality will be       **/
/** abstracted for the time being and can be later on modeled,   **/
/** depending upon the requirements and the type of studies      **/
/** required.                                                    **/

/* The following defines the SOF types which is used to set the */
/* value in the packet field, SOF                               */
/* The initiate ones are not used.              				*/
typedef enum
    {		
	FcC_SOF_Connect_Class1 = 1,
	FcC_SOF_Initiate_Class1,
	FcC_SOF_Normal_Class1,
	FcC_SOF_Initiate_Class2,
	FcC_SOF_Normal_Class2,
	FcC_SOF_Initiate_Class3,
	FcC_SOF_Normal_Class3,
	FcC_SOF_Fabric          /* For inter-fabric communication. We be discarded by the rest */
    } FcT_SOF_Type;


/* The following defines the EOF types which is used to set the */
/* value in the packet field, EOF                               */
typedef enum
    {
	FcC_EOF_Terminate = 0,      /* All the frames for a given seq. are sent */
	FcC_EOF_Disconn_Terminate,  /* Remove a dedicated connection thru a fabric if present */
	FcC_EOF_Abort,
	FcC_EOF_Normal,
	FcC_EOF_Disconn_Terminate_Invalid,
	FcC_EOF_Normal_Invalid
    } FcT_EOF_Type;


/* The following are the types of primitive signals used to */
/* send inbetween the frames and also for ACk.              */
typedef enum
    {
	FcC_Prim_Sig_Idle = 0,
	FcC_Prim_Sig_R_RDY
    } FcT_Prim_Sig_Type;


/* The following are the types of primitive seq used for */
/* flow control and other purposes                       */
typedef enum
    {
	FcC_Prim_Seq_Offline = 0,
	FcC_Prim_Seq_Not_Oper,
	FcC_Prim_Seq_Link_Reset,
	FcC_Prim_Seq_Link_Reset_Resp
    } FcT_Prim_Seq_Type;


/* The following describes the values for the F_CTL bits */
/* each bit at a time.                                   */

typedef enum 
    {
	FcC_F_CTL_Ex_Context_Orig = 0,
	FcC_F_CTL_Ex_Context_Resp
	} FcT_F_CTL_Ex_Context;

typedef enum 
    {
	FcC_F_CTL_Seq_Context_Init = 0,
	FcC_F_CTL_Seq_Context_Recip
	} FcT_F_CTL_Seq_Context;

typedef enum 
    {
	FcC_F_CTL_First_Seq_Other = 0, /* Seq other than first of the exchange */ 
	FcC_F_CTL_First_Seq_First      /* First seq of the exchange            */
	} FcT_F_CTL_First_Seq;

typedef enum 
    {
	FcC_F_CTL_Last_Seq_Other = 0,
	FcC_F_CTL_Last_Seq_Last
	} FcT_F_CTL_Last_Seq;


typedef enum 
    {
	FcC_F_CTL_End_Seq_Other = 0,
	FcC_F_CTL_End_Seq_Last
	} FcT_F_CTL_End_Seq;

typedef enum
    {
	FcC_F_CTL_Abort_Seq_Not_Set = 0, /* Set for the data packets, ACk etc. */
	FcC_F_CTL_Abort_Seq_Set,         /* Set when the ABRT message is sent. */
	FcC_F_CTL_Abort_Seq_Recov        /* Set when the RECOV message is sent */ 
	} FcT_F_CTL_Abort_Seq;

/* This is used only for Class 1 service */
typedef enum 
    {
	FcC_F_CTL_End_Conn_Active = 0,
	FcC_F_CTL_End_Conn_Pending
	} FcT_F_CTL_End_Conn;

/* This is used only for Class 1 service */
typedef enum 
    {
	FcC_F_CTL_Chain_Seq_Inactive = 0,
	FcC_F_CTL_Chain_Seq_Active
	} FcT_F_CTL_Chain_Seq;

/* This is used only for Class 1 service */
typedef enum 
    {
	FcC_F_CTL_Seq_Ini_Hold = 0,
	FcC_F_CTL_Seq_Ini_Transfer
	} FcT_F_CTL_Seq_Ini;

typedef enum 
    {
	FcC_F_CTL_X_ID_Reassign_Yes = 0,
	FcC_F_CTL_X_ID_Reassign_No
	} FcT_F_CTL_X_ID_Reassign;

typedef enum 
    {
	FcC_F_CTL_X_ID_Invalidate_Yes = 0,
	FcC_F_CTL_X_ID_Invalidate_No
	} FcT_F_CTL_X_ID_Invalidate;

typedef enum 
    {
	FcC_F_CTL_ReTx_Seq_Orig = 0,
	FcC_F_CTL_ReTx_Seq_Retx
	} FcT_F_CTL_ReTx_Seq;

typedef enum 
    {
	FcC_F_CTL_Uni_Tx_No = 0,
	FcC_F_CTL_Uni_Tx_Yes
	} FcT_F_CTL_Uni_Tx;

typedef enum 
    {
	FcC_F_CTL_Cont_Seq_No = 0,
	FcC_F_CTL_Cont_Seq_Follow_Immediate,
	FcC_F_CTL_Cont_Seq_Follow_Soon,
	FcC_F_CTL_Cont_Seq_Follow_Delayed
	} FcT_F_CTL_Cont_Seq;

typedef enum 
    {
	FcC_F_CTL_Rel_Offset_No = 0,
	FcC_F_CTL_Rel_Offset_Yes
	} FcT_F_CTL_Rel_Offset;

typedef enum 
    {
	FcC_F_CTL_Fill_Words_Zero = 0,
	FcC_F_CTL_Fill_Words_One,
	FcC_F_CTL_Fill_Words_Two,
	FcC_F_CTL_Fill_Words_Three
	} FcT_F_CTL_Fill_Words;

typedef enum
	{
	FcC_Parameter_Data_Not_Used = 0,
	FcC_Parameter_Control_Not_Used,	
	FcC_Parameter_Ack_0,
   	FcC_Parameter_Ack_1,
	FcC_Parameter_Ack_N
	} FcT_Parameter;
	


/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*		     DATA STRUCTURES    	       */		
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

typedef struct
	{
	int                r_ctl;
	FcT_Port_Address   source_addr;
	FcT_Port_Address   dest_addr;
	int                type;
	/* The following fields are for F_CTL field */
	int                exch_context;
	int                seq_context;
	int                first_Seq;
	int                last_seq;
	int                end_seq;
	int                abort_seq;
	int                end_conn;
	int                chain_seq;
	int                seq_init;
	int                x_id_reassign;
	int                x_id_invalidate;
	int                retx_seq;
	int                uni_tx;
	int                cont_seq;
	int                rel_offset;
	int                fill_words;
	/* End of F_CTL fields                      */
	int                seq_id;
	int                df_ctl;
	int                seq_cnt;
	FcT_Port_Address   ox_id;
	FcT_Port_Address   rx_id;
	int                param;
	} FcT_Header_Format;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _FC_PACKET_H_INCLUDED_ */












