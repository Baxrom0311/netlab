/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/server_support.ets.h (1938 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* server_support.ets.h */
/* Routines common to server ets */

/****************************************/
/*      Copyright (c)  2002-2008               */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    3400 International Drive, N.W.    */
/*       Washington, D.C., U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _SERVER_SUPPORT_ETS_H
#define _SERVER_SUPPORT_ETS_H

#if defined (__cplusplus)
extern "C" {
#endif

/* Create a structure to hold the state of the overwrite dialog box */
typedef struct
	{
	const char *	job_name;
	EtsT_Boolean *	overwrite_all;
	EtsT_Boolean *	cancel;
	EtsT_Boolean	overwrite;
	}
	ServerT_Support_Overwrite_State;

	
	
/* The following are utility functions that are used by other ETS handlers	*/

DLLEXPORT EtsT_Boolean
server_support_node_exists_by_model_name (const char* node_model_name, EtsT_Obj_Handle* node_obj_handle);

DLLEXPORT EtsT_Obj_Handle
server_support_node_create (const char* model_name, const char* node_name, int offset);

DLLEXPORT EtsT_Obj_Handle
server_support_node_create_x_y (const char* model_name, const char* node_name, int x_offset, int y_offset);

DLLEXPORT void 
server_support_find_server_config (EtsT_Obj_Handle * definer_handle);

DLLEXPORT void 
server_support_find_task_config (EtsT_Obj_Handle * definer_handle);


/* String comparison for lists */
DLLEXPORT int	
server_support_string_compare (const void *a, const void * b);

DLLEXPORT char * 
server_support_copy_string (const char *string_ptr);

DLLEXPORT EtsT_Boolean
server_support_check_overwrite (const char *name_ptr, EtsT_Boolean *overwrite_all, EtsT_Boolean *cancel);

DLLEXPORT char *
server_support_get_unquoted_string (char * quoted_str);

DLLEXPORT EtsT_Compcode
server_support_get_server_name (const char * server_definition_line, char * server_name);

#if defined (__cplusplus)
}
#endif

#endif
