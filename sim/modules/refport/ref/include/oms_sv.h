/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_sv.h (8295 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/**	oms_sv.h							**/
/** OPNET Model Support package to 		**/
/** translate symbols to values.		**/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_SV_H_INCL_
#define _OMS_SV_H_INCL_

/****** Include directives ******/
#include <opnet.h>
#include <prg_vector.h>

EXTERN_C_BEGIN

/* Types of packages.			*/
typedef enum OmsT_Sv_Package_Type
	{
	OmsC_Sv_Package_Type_Port,
	OmsC_Sv_Package_Type_Protocol,
	OmsC_Sv_Package_Type_Dscp,
	OmsC_Sv_Package_Type_Tos,
	OmsC_Sv_Package_Type_Precedence,
	OmsC_Sv_Package_Type_Number,
	OmsC_Sv_Package_Num_Types /* Keep last */
	} OmsT_Sv_Package_Type;

/* Data type representing a number.							*/
typedef OpT_Int32	OmsT_Sv_Number;

/* Data type to store a range.								*/
/* If the range represents a single number, the start and	*/
/* end values will be the same.								*/
typedef struct OmsT_Sv_Range
	{
	OmsT_Sv_Number		start_value;
	OmsT_Sv_Number		end_value;
	} OmsT_Sv_Range;

/* Wrapper around OmsT_Sv_Range to store the string		*/
/* string representation of the range specified by the user	*/
typedef struct OmsT_Sv_Range_Spec
	{
	OmsT_Sv_Range	number_range;
	char*			user_specification;
	} OmsT_Sv_Range_Spec;

/* Macro representing an invalid number.					*/
#define		OMSC_SV_NUMBER_INVALID	((OmsT_Sv_Number) -100)

/* Global constant representing an invalid range.			*/
extern const OmsT_Sv_Range oms_sv_range_invalid;

/* Typedef the data types to be used with the port package.	*/
typedef OmsT_Sv_Number 		OmsT_Sv_Port_Number;
typedef OmsT_Sv_Range  		OmsT_Sv_Port_Info;
typedef OmsT_Sv_Range_Spec	OmsT_Sv_Port_Specification;
#define		OMSC_SV_PORT_INVALID		OMSC_SV_NUMBER_INVALID

/* Typedef the data types to be used with the protocol package.	*/
typedef OmsT_Sv_Number 		OmsT_Sv_Protocol_Number;
typedef OmsT_Sv_Range  		OmsT_Sv_Protocol_Info;
typedef OmsT_Sv_Range_Spec	OmsT_Sv_Protocol_Specification;
#define		OMSC_SV_PROTOCOL_INVALID	OMSC_SV_NUMBER_INVALID

/* Typedef the data types to be used with the dscp package.	*/
typedef OmsT_Sv_Number 		OmsT_Sv_Dscp_Number;
typedef OmsT_Sv_Range  		OmsT_Sv_Dscp_Info;
typedef OmsT_Sv_Range_Spec	OmsT_Sv_Dscp_Specification;
#define		OMSC_SV_DSCP_INVALID		OMSC_SV_NUMBER_INVALID

/* Typedef the data types to be used with the tos package.	*/
typedef OmsT_Sv_Number 		OmsT_Sv_Tos_Number;
typedef OmsT_Sv_Range  		OmsT_Sv_Tos_Info;
typedef OmsT_Sv_Range_Spec	OmsT_Sv_Tos_Specification;
#define		OMSC_SV_TOS_INVALID		OMSC_SV_NUMBER_INVALID

/* Typedef the data types to be used with the precedence package.	*/
typedef OmsT_Sv_Number 		OmsT_Sv_Precedence_Number;
typedef OmsT_Sv_Range  		OmsT_Sv_Precedence_Info;
typedef OmsT_Sv_Range_Spec	OmsT_Sv_Precedence_Specification;
#define		OMSC_SV_PRECEDENCE_INVALID		OMSC_SV_NUMBER_INVALID

/* Publicly accessible functions							*/
OmsT_Sv_Range	oms_sv_range_parse (const char* range_str, OmsT_Sv_Package_Type package_type);
PrgT_Vector*	oms_sv_range_list_parse (char* range_list_str, OmsT_Sv_Package_Type package_type);
void			oms_sv_package_mem_free (OmsT_Sv_Package_Type package_type);
void			oms_sv_mapping_table_print (OmsT_Sv_Package_Type package_type);

/* Function to parse a single port range specification.		*/
/* The port range can be specified in three formats.		*/
/* 1) A single port number specified numerically (e.g. 80)	*/
/* 2) A hyphen separated range (e.g. 20-80)					*/
/* 3) A symbolic port name (case sensistive) (e.g. http)	*/
/* Any number of white space characters are allowed before	*/
/* and after the port specification.						*/
/* Note: In format (2) the individual port numbers have to	*/
/* be numeric. i.e ftp-http is not valid.					*/
/* If the given string is not in one of the formats given	*/
/* above, the start and end values of the returned structure*/
/* will be set to OMSC_PORT_NUMBER_INVALID.					*/
#define oms_sv_port_range_parse(_range_str)			oms_sv_range_parse (_range_str, OmsC_Sv_Package_Type_Port)
#define oms_sv_protocol_range_parse(_range_str)		oms_sv_range_parse (_range_str, OmsC_Sv_Package_Type_Protocol)
#define oms_sv_dscp_range_parse(_range_str)			oms_sv_range_parse (_range_str, OmsC_Sv_Package_Type_Dscp)
#define oms_sv_tos_range_parse(_range_str)			oms_sv_range_parse (_range_str, OmsC_Sv_Package_Type_Tos)
#define oms_sv_precedence_range_parse(_range_str)	oms_sv_range_parse (_range_str, OmsC_Sv_Package_Type_Precedence)
#define oms_sv_number_range_parse(_range_str)		oms_sv_range_parse (_range_str, OmsC_Sv_Package_Type_Number)

/* Function to parse a space separated list of port ranges.	*/
/* Each element of the vector returned will be a pointer to	*/
/* an OmsT_Port_Specification structure. The client is		*/
/* responsible for freeing the memory allocated to the		*/
/* vector and its contents.									*/
/* The user_specification field in each structure will		*/
/* point to the portion of the input string representing	*/
/* that particular port range. Spaces in the input string	*/
/* may be replaced with characters to make this possible.	*/
/* If the record_user_input flag is enabled, the user_input	*/
/* field in each port range will point to the portion of the*/
/* input string representing that port range. Spaces in the	*/
/* input string will be replaced with null characters to	*/
/* make this possible.										*/
/* Error handling:											*/
/* 1) If the given string does not contain any non-space	*/
/*    characters, PRGC_NIL will be returned.				*/
/* 2) Even if a particular port range is invalid, there will*/
/*    be a corresponding entry in the vector, but the		*/
/*    port numbers will be set to OMSC_PORT_NUMBER_INVALID	*/
#define oms_sv_port_range_list_parse(_range_str)		oms_sv_range_list_parse (_range_str, OmsC_Sv_Package_Type_Port)
#define oms_sv_protocol_range_list_parse(_range_str)	oms_sv_range_list_parse (_range_str, OmsC_Sv_Package_Type_Protocol)
#define oms_sv_dscp_range_list_parse(_range_str)		oms_sv_range_list_parse (_range_str, OmsC_Sv_Package_Type_Dscp)
#define oms_sv_tos_range_list_parse(_range_str)			oms_sv_range_list_parse (_range_str, OmsC_Sv_Package_Type_Tos)
#define oms_sv_precedence_range_list_parse(_range_str)	oms_sv_range_list_parse (_range_str, OmsC_Sv_Package_Type_Precedence)
#define oms_sv_number_range_list_parse(_range_str)		oms_sv_range_list_parse (_range_str, OmsC_Sv_Package_Type_Number)

/* Free the memory allocated to all internal global			*/
/* variables.												*/
#define oms_sv_port_package_mem_free()			oms_sv_package_mem_free (OmsC_Sv_Package_Type_Port)
#define oms_sv_protocol_package_mem_free()		oms_sv_package_mem_free (OmsC_Sv_Package_Type_Protocol)
#define oms_sv_dscp_package_mem_free()			oms_sv_package_mem_free (OmsC_Sv_Package_Type_Dscp)
#define oms_sv_tos_package_mem_free()			oms_sv_package_mem_free (OmsC_Sv_Package_Type_Tos)
#define oms_sv_precedence_package_mem_free()	oms_sv_package_mem_free (OmsC_Sv_Package_Type_Precedence)
#define oms_sv_number_package_mem_free()		oms_sv_package_mem_free (OmsC_Sv_Package_Type_Number)

/* Function to print out the port name -> number mapping	*/
/* table. (Useful for debugging.)							*/
#define oms_sv_port_mapping_table_print()		oms_sv_mapping_table_print (OmsC_Sv_Package_Type_Port)
#define oms_sv_protocol_mapping_table_print()	oms_sv_mapping_table_print (OmsC_Sv_Package_Type_Protocol)
#define oms_sv_dscp_mapping_table_print()		oms_sv_mapping_table_print (OmsC_Sv_Package_Type_Dscp)

#define oms_sv_range_check(_range, _number)	\
	((Boolean) (((_number) >= (_range).start_value) && ((_number) <= (_range).end_value)))
#define oms_sv_range_is_valid(_range) \
	((Boolean) (((_range).start_value != OMSC_SV_NUMBER_INVALID) && ((_range).end_value != OMSC_SV_NUMBER_INVALID)))

DLLEXPORT void		oms_sv_app_symbol_for_port_get (OpT_Int32 src_port, OpT_Int32 dest_port, OpT_Int32 proto, char* str);	
DLLEXPORT void		oms_sv_dscp_symbol_for_number_get (OpT_Int32 number, char* str);

DLLEXPORT void*				oms_sv_range_spec_copy (void* range_spec_ptr);
DLLEXPORT PrgT_Compcode		oms_sv_range_spec_free (void* range_spec_ptr);

EXTERN_C_END

#endif
