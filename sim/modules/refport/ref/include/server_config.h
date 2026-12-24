/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/server_config.h (11050 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* server_config.h */
/* State and functions for the configure servers process */

/****************************************/
/*          Copyright (c)    2003-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef HDR_SERVER_CONFIG_GUI_H
#define HDR_SERVER_CONFIG_GUI_H

#include <string.h>
#include <stdlib.h> /* for system () */
#include <stdio.h> /* for fopen/fprintf/etc */
#include <ctype.h>

#include "prg.h"
#include "ets_client.h"
#include "prg_prototypes.h"

#include "ets_api.h"
#include "ets_api_sce.h"

#ifndef HDR_PRG_H
#include "prg.h"
#endif

#ifndef PRG_DL_H
#include "prg_dl.h"
#endif

#include "ets_api_gui.h"

EXTERN_C_BEGIN

/* These defined for UNIX porting  */
#ifndef HOST_PC_INTEL_WIN32
#define PATH_SEPARATOR_STR "/"
#define PATH_SEPARATOR_CHAR '/'
#else
#define PATH_SEPARATOR_STR "\\"
#define PATH_SEPARATOR_CHAR '\\'
#endif

/* short hand notation */
#define PS PATH_SEPARATOR_STR
#define PC PATH_SEPARATOR_CHAR

#define SERVERC_CONFIG_STR_LEN 		512

/* State members common to both the dboxes							*/
typedef struct ServerT_Config_Common_Data
	{
	int 		m_warning_error_printed;
	int			m_paging_sys_msg_printed;
	} ServerT_Config_Common_Data;

/* State associated with "Config Server Using SCE Templates" dbox	*/
typedef struct ServerT_Config_SCE_Template_State 
	{
	Prg_List 					m_server_list;
	Prg_List					m_file_type_list;
	char *						m_open_dir_str;
	int							m_current_server_index;
	int							m_AS400_file_selection;	
	ServerT_Config_Common_Data	m_common_data;
	} ServerT_Config_SCE_Template_State;

/* State associated with "Config Servers from SCE Model Files" dbox	*/
typedef struct ServerT_Config_SCE_Model_State
	{
	Prg_List					m_server_list;
	ServerT_Config_Common_Data	m_common_data;
	} ServerT_Config_SCE_Model_State;

/* Information associated with each server being displayed in the	*/
/* "Config Server Using SCE Templates" dbox							*/
typedef struct ServerT_Config_Template_Server_Info
	{
	char 	* 						m_server_name;
	EtsT_Obj_Handle					m_server_node_hndl;
	EtsT_Boolean 					m_config_now;
	EtsT_Sce_Characterization_Type	m_characterization_type;
	PrgT_List *						m_filename_lptr; 
	char *							m_template_name_ptr;

	char *							m_transactions_for_template_ptr;
	int								m_transactions_status;
	EtsT_Sce_Template_Job_List *	m_transactions_lptr_from_template;
	EtsT_Sce_Template_Job_List *	m_transactions_lptr_current;
	} ServerT_Config_Template_Server_Info;

/* State information associated with the transaction count dbox		*/
typedef struct ServerT_Config_Transaction_Counts_State 
	{
	ServerT_Config_Template_Server_Info *		m_server_info;
	EtsT_Sce_Template_Job_List *				m_jobs_lptr;
	} ServerT_Config_Transaction_Counts_State;

/* Information associated with each server being displayed in the	*/
/* "Config Servers from SCE Model Files" dbox						*/
typedef struct ServerT_Config_SCE_Model_Server_Info
	{
	char 	* 			m_server_name;
	EtsT_Obj_Handle		m_server_node_hndl;
	EtsT_Boolean 		m_config_now;
	char 	*			m_model_name_ptr;
	} ServerT_Config_SCE_Model_Server_Info;


/**** Prototypes ****/
DLLEXPORT int
server_config_set_advanced_server_attributes (EtsT_Obj_Handle server_config_hndl, EtsT_Obj_Handle node_hndl, 
									const char * server_name, EtsT_Sce_Characterization * characterization_ptr,
									ServerT_Config_Common_Data * flags);

/* Load dialogs	*/
DLLEXPORT void
server_config_from_template_load_dbox (void);

DLLEXPORT void
server_config_from_model_load_dbox (void);

/* Initialization */
DLLEXPORT void
server_config_using_template_dbox_proc (EtsT_Dbox * dbox_ptr, EtsT_Message message,
						 EtsT_Submessage submsg, const char *chr, void *not_used_ptr);
DLLEXPORT void
server_config_transactions_dbox_proc (EtsT_Dbox * dbox_ptr, EtsT_Message message,
						 EtsT_Submessage submsg, const char *chr, void *not_used_ptr);
DLLEXPORT void
server_config_from_model_dbox_proc (EtsT_Dbox * dbox_ptr, EtsT_Message message,
						 EtsT_Submessage submsg, const char *chr, void *not_used_ptr);


/* Table procs for configuring servers using SCE templates	*/
DLLEXPORT const char *
server_config_using_template_dbox_tbl_display (EtsT_Dbox* dbox_ptr, const char *control_name, 
								int row, int column, void *not_used_ptr);
DLLEXPORT const char*
server_config_using_template_dbox_tbl_tooltip (EtsT_Dbox* dbox_ptr, const char* ctl_name, 
								int row, int column, void* not_used_ptr);
DLLEXPORT  void
server_config_using_template_dbox_tbl_click (EtsT_Dbox* dbox_ptr, const char* ctl_name, 
							  int row, int column, void* not_used_ptr);
DLLEXPORT void
server_config_using_template_dbox_tbl_store (EtsT_Dbox *dbox_ptr, const char *control_name,
							  int row, int column, void *value_ptr, void *not_used_ptr);

/* Table procs for setting transaction counts	*/
DLLEXPORT const char *
server_config_transactions_dbox_tbl_display (EtsT_Dbox* dbox_ptr, const char *control_name, 
								int row, int column, void *not_used_ptr);
DLLEXPORT const char*
server_config_transactions_dbox_tbl_tooltip (EtsT_Dbox* dbox_ptr, const char* ctl_name, 
								int row, int column, void* not_used_ptr);
DLLEXPORT  void
server_config_transactions_dbox_tbl_click (EtsT_Dbox* dbox_ptr, const char* ctl_name, 
							  int row, int column, void* not_used_ptr);
DLLEXPORT void
server_config_transactions_dbox_tbl_store (EtsT_Dbox *dbox_ptr, const char *control_name,
							  int row, int column, void *value_ptr, void *not_used_ptr);


/* Table procs for configuring servers using SCE model files	*/
DLLEXPORT const char *
server_config_from_model_dbox_tbl_display (EtsT_Dbox* dbox_ptr, const char *control_name, 
								int row, int column, void *not_used_ptr);
DLLEXPORT void
server_config_from_model_dbox_tbl_store (EtsT_Dbox *dbox_ptr, const char *control_name,
							  int row, int column, void *value_ptr, void *not_used_ptr);
DLLEXPORT  void
server_config_from_model_dbox_tbl_click (EtsT_Dbox* dbox_ptr, const char* ctl_name, 
							  int row, int column, void* not_used_ptr);
DLLEXPORT const char*
server_config_from_model_dbox_tbl_tooltip (EtsT_Dbox* dbox_ptr, const char* ctl_name, 
								int row, int column, void* not_used_ptr);

/* Button click handlers for configuring servers using SCE templates	*/
DLLEXPORT void
server_config_using_template_dbox_import_none (EtsT_Dbox *dbox_ptr, EtsT_Message message_str, 
							  EtsT_Submessage submessage_str, char * char_unused_str, 
							  void * void_unused_str);
DLLEXPORT void
server_config_using_template_dbox_import_all (EtsT_Dbox *dbox_ptr, EtsT_Message message_str, 
							   EtsT_Submessage submessage_str, char * char_unused_str, 
							   void * void_unused_str);		
DLLEXPORT void
server_config_using_template_dbox_cancel (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
						   EtsT_Submessage submessage_str, char * char_unused_str, 
						   void * void_unused_str);

/* Main server population procs (okay btn)			 					*/
DLLEXPORT void
server_config_using_template_dbox_ok (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
					   EtsT_Submessage submessage_str, char * char_unused_str, 
					   void * void_unused_str);

DLLEXPORT void
server_config_transactions_dbox_cancel (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
						   EtsT_Submessage submessage_str, char * char_unused_str, 
						   void * void_unused_str);

DLLEXPORT void
server_config_transactions_dbox_ok (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
						   EtsT_Submessage submessage_str, char * char_unused_str, 
						   void * void_unused_str);

/* Dummy callback for the Ets_Prompt_Dbox_Generic_Create dbox			*/
DLLEXPORT EtsT_Prompt_Dbox_Status
dummy_ok_callback (EtsT_Dbox * PRG_ARG_UNUSED(dbox_ptr), EtsT_Prompt_Dbox_Event  PRG_ARG_UNUSED(event));


/* Button click handlers for configuring servers using SCE templates	*/
DLLEXPORT void
server_config_from_model_dbox_import_none (EtsT_Dbox *dbox_ptr, EtsT_Message message_str, 
							  EtsT_Submessage submessage_str, char * char_unused_str, 
							  void * void_unused_str);
DLLEXPORT void
server_config_from_model_dbox_import_all (EtsT_Dbox *dbox_ptr, EtsT_Message message_str, 
							   EtsT_Submessage submessage_str, char * char_unused_str, 
							   void * void_unused_str);		
DLLEXPORT void
server_config_from_model_dbox_cancel (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
						   EtsT_Submessage submessage_str, char * char_unused_str, 
						   void * void_unused_str);

/* Main server population procs (okay btn) */
DLLEXPORT void
server_config_from_model_dbox_ok (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
					   EtsT_Submessage submessage_str, char * char_unused_str, 
					   void * void_unused_str);


/* Button click handlers only used when configuring servers using SCE templates	*/
/* File chooser procs */
DLLEXPORT int 
server_config_file_chooser_ok (void *dbox_ptr, const char *path, const char *file_type);

DLLEXPORT void 
server_config_file_chooser_close (void *client_state_ptr, int cancel_flag);


/* AS/400 procs */
DLLEXPORT void
server_config_as400_file_select_proc (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
							   		  EtsT_Submessage submessage_str, char * char_unused_str, 
							   		  void * void_unused_str);
DLLEXPORT void
server_config_as400_file_select_ok (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
							   		EtsT_Submessage submessage_str, char * char_unused_str, 
							   		void * void_unused_str);
DLLEXPORT void
server_config_as400_file_select_cancel (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
							   			EtsT_Submessage submessage_str, char * char_unused_str, 
									   	void * void_unused_str);
DLLEXPORT void
server_config_as400_file_select_disk (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
							   		  EtsT_Submessage submessage_str, char * char_unused_str, 
							   		  void * void_unused_str);
DLLEXPORT void
server_config_as400_file_select_jobs (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
							   		  EtsT_Submessage submessage_str, char * char_unused_str, 
							   		  void * void_unused_str);
DLLEXPORT void
server_config_as400_file_select_cpu (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
							   		 EtsT_Submessage submessage_str, char * char_unused_str, 
							   		 void * void_unused_str);
DLLEXPORT void
server_config_as400_file_select_sys (EtsT_Dbox *dbox_ptr, EtsT_Message message_str,  
								     EtsT_Submessage submessage_str, char * char_unused_str, 
							   		 void * void_unused_str);
DLLEXPORT int 
server_config_as400_file_chooser_ok (void *dbox_ptr, const char *path, const char *file_type);
DLLEXPORT void 
server_config_as400_file_chooser_close (void *client_state_ptr, int cancel_flag);

/* Utility function to get the value of env. preference: "vne_import_ssm_directory"	*/
DLLEXPORT PrgT_Compcode
server_config_get_vne_path_name (char * path_name);

EXTERN_C_END

#endif


