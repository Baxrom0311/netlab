/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mipv6_defs.h (2813 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* mipv6_defs.h: Header file with MIPv6 definitions.	*/

/****************************************/
/*      Copyright (c) 2004-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*          Bethesda, MD, U.S.A.        */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _MIPV6_DEFS_H_INCL_
#define _MIPV6_DEFS_H_INCL_

#include <opnet.h>
#include <prg_bin_hash.h>

#define	MIPV6C_MOB_MSG_COUNT	8	

EXTERN_C_BEGIN

	
/* Define the binding cache table as a binary 	*/
/* hash table.									*/	
typedef PrgT_Bin_Hash_Table	Mipv6T_Bind_Cache_Hash_Table;

/* Define the binding update list as a binary	*/
/* hash table.									*/
typedef PrgT_Bin_Hash_Table	Mipv6T_Bind_Update_List_Hash_Table;
	
/*********  	Enum types.				*********/

/* Values used by the status field in an 		*/
/* Acknowledgement 	mobility message.			*/
typedef enum Mipv6T_Bind_Ack_Status_Value
	{
	Mipv6C_Binding_Update_Accepted,
	Mipv6C_Accepted_But_Prefix_Disc_Neccesary,
	Mipv6C_Reason_Unespecified = 128,
	Mipv6C_Aministratively_Prohibited,
	Mipv6C_Insuffcient_Resources,
	Mipv6C_Home_Registration_Not_Supported,
	Mipv6C_Not_Home_Subnet,
	Mipv6C_Not_Ha_For_This_Mn,
	Mipv6C_Dup_Address_Detection_Failed,
	Mipv6C_Seq_Number_Out_of_Window,
	Mipv6C_Expired_Home_Nonce_Index,
	Mipv6C_Expired_Care_Of_Nonce_Index,
	Mipv6C_Expired_Nonces,
	Mipv6C_Reg_Type_Chance_Disallowed
	} Mipv6T_Bind_Ack_Status_Value;

/* Values used by the status field in an Error	*/
/* mobility message.							*/
typedef enum Mipv6T_Bind_Error_Status_Value
	{
	Mipv6C_Unknown_Bind_Address = 1,
	Mipv6C_Unrecognized_Mh_Type_Value
	} Mipv6T_Bind_Error_Status_Value;

/* Constants that identify the mobility message	*/
/* types.										*/
typedef enum Mipv6T_Mobity_Hdr_Type
	{
	Mipv6C_Bind_Ref_Req,
	Mipv6C_Home_Test_Init,
	Mipv6C_Care_Of_Test_Init,
	Mipv6C_Home_Test,
	Mipv6C_Care_Of_Test,
	Mipv6C_Bind_Update,
	Mipv6C_Bind_Ack,
	Mipv6C_Bind_Error
	} Mipv6T_Mobity_Hdr_Type;

/* Constants to set the status of a Binding 	*/
/* Update List entry.							*/
typedef enum Mipv6T_Bind_Update_Entry_Status
	{
	Mipv6C_Bind_Update_Entry_Not_Found 			= 0,
	Mipv6C_Bind_Update_Entry_Route_Pending 		= 1,
	Mipv6C_Bind_Update_Entry_Reg_Pending	 	= 2,	
	Mipv6C_Bind_Update_Entry_Binding_Complete 	= 3,
	Mipv6C_Bind_Update_Entry_Unreg_Pending		= 4,	
	Mipv6C_Bind_Update_Entry_No_Future_Binding	= 5
	} Mipv6T_Bind_Update_Entry_Status;

/* MIPv6 node types definition.					*/
typedef enum 
	{
	Mipv6C_None					= 0,
	Mipv6C_Mobile_Node 			= 1,
	Mipv6C_Mobile_Router	 	= 2,
	Mipv6C_Home_Agent			= 3,
	Mipv6C_Correspondent_Node 	= 4,
	Mipv6C_Foreign_Router		= 5
	} Mipv6T_Node_Type;		
	
	
EXTERN_C_END

#endif /* #ifndef _MIPV6_SUPPORT_H_INCL_ */



