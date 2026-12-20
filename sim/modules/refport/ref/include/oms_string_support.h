/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_string_support.h (2982 bytes). Not our work. Used
 * under the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_addr_v4.ex.c, and the only header of that closure this tree did
 * not already carry.
 */
/**	oms_string_support.h				**/
/**	OPNET model support sub-package     **/
/**	for string manipulation.			**/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_STRING_SUPPORT_H_INCL_
#define _OMS_STRING_SUPPORT_H_INCL_

/****** Include directives ******/
#include <opnet.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Bit flags to passed in the options argument of oms_string_compare_proc	*/
#define	OMSC_STRING_CMP_CASE_INSENSITIVE	((OpT_uInt32) 1 << 0)
#define	OMSC_STRING_CMP_TRIM_WHITESPACE		((OpT_uInt32) 1 << 1)

/* Maximum string length supported.			*/
#define OMSC_STRING_MAX_LEN					1024

/* Enumerated type indicating the side on	*/
/* which a string must be pruned.			*/
typedef enum OmsT_String_Prune_Side
	{
	OmsC_String_Prune_Left,
	OmsC_String_Prune_Right,
	OmsC_String_Prune_Center
	} OmsT_String_Prune_Side;

/****** Externally Callable Functions ******/
void      				oms_string_leading_and_trailing_spaces_remove (char* string);
char *					oms_string_white_space_trim (char *str);
char*					oms_string_shorten (char* long_string, int max_length);
int						oms_string_char_count (const char* string, char character);
int						oms_string_compare (const char* s1, const char* s2, OpT_uInt32 options);
int						oms_string_compare_proc (const void* str1, const void* str2);
int						oms_string_to_int (const char* string, int min_value, int max_value, Boolean* error_ptr);
double					oms_string_to_double_unlocalize (const char* string);
char*					oms_string_prune (char* string, int max_length, OmsT_String_Prune_Side side);

/* The following functions convert integers into unique	*/
/* strings. The string is actually a reverse hexa-		*/
/* decimal notation, useful for creating hash keys from	*/
/* integers. The functions are much more efficient than	*/
/* using sprintf. These functions assume that the 	 	*/
/* calling function has allocated sufficient memory to	*/
/* store the string.									*/
int  		oms_string_reverse_hex_from_int32 (char* str, OpT_Int32 num);
int 		oms_string_reverse_hex_from_int64 (char* str, OpT_Int64 num);
int			oms_string_reverse_hex_from_uint32 (char* str, OpT_uInt32 num);
int 		oms_string_reverse_hex_from_uint64 (char* str, OpT_uInt64 num);

#define		oms_string_hash_key_from_int32(_str, _num) 		oms_string_reverse_hex_from_int32 (_str, _num)
#define		oms_string_hash_key_from_int64(_str, _num)		oms_string_reverse_hex_from_int64 (_str, _num)
#define		oms_string_hash_key_from_uint32(_str, _num) 	oms_string_reverse_hex_from_uint32 (_str, _num)
#define		oms_string_hash_key_from_uint64(_str, _num) 	oms_string_reverse_hex_from_uint64 (_str, _num)

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
