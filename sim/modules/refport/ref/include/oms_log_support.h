/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_log_support.h (1945 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/**	oms_log_support.h					**/
/**	OPNET model support sub-package     **/
/**	for simulation log handling.		**/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_LOG_SUPPORT_H_INCL_
#define _OMS_LOG_SUPPORT_H_INCL_

/****** Include directives ******/
#include <opnet.h>
#include <math.h>

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/****** Data Structures ******/

struct OmsT_Log;	
typedef struct OmsT_Log *  OmsT_Log_Handle;
#define OMSC_LOG_HANDLE_INVALID	((OmsT_Log_Handle) OPC_NIL)

/********** Constants ***********/

#define	OmsC_Log_Max_Entry_Size	   3000

/************ MACROS ************/

/* Macro for ensuring that a log message is written only once */
#define OMSC_LOG_WRITE_ONLY_ONCE \
	{\
	static log_written = OPC_FALSE;\
	if (log_written) FOUT;\
	log_written = OPC_TRUE;\
	}

/****** Function Protoypes ******/
OMSC_EXPORT  OmsT_Log_Handle
oms_log_handle_create (Log_Category category, const char* class_name, const char* subclass, 
	int incident_limit, double log_dump_time, const char* header, const char* tail);

OMSC_EXPORT void 
oms_log_message_append (OmsT_Log_Handle oms_loghandle, const char* format, ...);

OMSC_EXPORT void
oms_log_message_append_unique (OmsT_Log_Handle oms_loghandle, const char* format, ...);

OMSC_EXPORT void 
oms_log_header_message_create (char * message_str, const char* format, ...);

OMSC_EXPORT void oms_log_handle_destroy (OmsT_Log_Handle oms_loghandle);

OMSC_EXPORT void oms_log_handle_severity_set (OmsT_Log_Handle oms_loghandle, PrgT_Log_Severity_Type severity);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
