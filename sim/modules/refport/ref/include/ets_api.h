/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\ets_api.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/ets_api.h (9484 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * The ETS (External Tool Support) API. Under OPD_DES, which the reference's op_mko sets for
 * every simulation compile and sim/modules/refport/CMakeLists.txt sets here, ets_api.h:113-116
 * includes p_ets.h and nothing else: the editor and GUI halves below it are not reached.
 * Reached by bgp, bridge_mac_relay_entity_v2 and lacp_l2 through include/dci_attr.h:32 and
 * include/dci_port_type.h:33, and by ovis_entity.h:19.
 */
/* ets_api.h */
/* Declarations for ets API */

/********************************************/
/*  	  Copyright (c) 1987-2007			*/
/*       (A Delaware Corporation)           */
/*    7255 Woodmont Av., Suite 250          */
/*     Bethesda, MD 20814, U.S.A.       	*/
/*         All Rights Reserved.             */
/********************************************/

/*  The purpose of the ets API is to allow programmatic configuration of  */
/*  opnet models and objects.  The API user may operate on models and     */
/*  objects in an opnet editor, create new models and objects, and read   */
/*  and write models to files.  The API user may read and write object    */
/*  attributes.  Support exists for compound and extended attributes.     */
/*  attributes, as well as attribute properties and public attribute      */
/*  descriptions.  The API user also has access to editor-specific        */
/*  functions for the various editors.                                    */
/*                                                                        */
/*  The API is broken down into sub-packages.  To give you an idea        */
/*  of what each sub-package allows you to do, here are some examples of  */
/*  capabilities of each sub-package:                                     */
/*                                                                        */
/*   o  Model - reading/writing models                                    */
/*            - getting the current (active) model                        */
/*            - making a model current (active)                           */
/*            - iterating through selected objects                        */
/*   o  Network - editing subnet properties                               */
/*              - getting the current (active) subnet                     */
/*              - making a subnet the current (active) subnet             */
/*   o  Topology - iterating through - children                           */
/*                                   - sub-objects                        */
/*                                   - associated objects                 */
/*                                   - connect objects                    */
/*               - finding an object's parent                             */
/*               - finding the top-level object of a model                */
/*   o  Object - creating/deleting/copying objects                        */
/*             - installing/uninstalling objects in models                */
/*             - editing object attributes                                */
/*             - selecting/deselecting objects                            */
/*   o  Extended attributes - getting/setting public attrdefs             */
/*                          - getting/setting comments, default values    */
/*                          - getting/setting attribute ranges            */
/*                          - adding/deleting attributes                  */
/*   o  Progress bar - creating a progress bar on the MMI                 */
/*                   - modifying the progress position of the bar         */
/*                   - removing a progress bar from the MMI               */
/*   o  State - associating generic pointers with unique names			  */
/*   o  Link Consistency - for marking links as inconsistent			  */
/*                                                                        */
/*                                                                        */
/*  Object and model handles cannot safely be reused from session to      */
/*  session.  Do so at your own risk.  (Opnet may crash if you try to     */
/*  use a handle whose corresponding object or model has ceased to        */
/*  exist.)                                                               */
/*                                                                        */
/*  A "session" is defined as a maximal period of time involving calls    */
/*  to this API without intervening program control returning to the main */
/*  opnet application.                                                    */
/*                                                                        */
/*  Any object returned from the object copy or create functions does     */
/*  not have a corresponding model.  It must be installed into a model    */
/*  in order to be useful.                                                */
/*                                                                        */
/*  If an error occurs in an operation which returns a handle, the        */
/*  "invalid" handle is returned.                                         */

#ifndef HDR_ETS_API_H
#define HDR_ETS_API_H

#if defined (__cplusplus)
extern "C" {
#endif

/* This data is a static variable that will cause a reference to a symbol	*/
/* that is defined in the ets library. Consequently, all ets client code 	*/
/* that includes this .h file will include a reference to this symbol.		*/

/* If the ets library is changed such that all clients must be recompiled	*/
/* to work with the new version of the ets library, then change this symbol	*/
/* By changing the symbol you will cause all old code that wasn't 			*/
/* recompiled to fail during the Dl_Load.									*/
/* If you add functions to the library you don't need to change the			*/
/* symbol. If you change binary semantics (such as inserting or changing 	*/
/* enum values or structure filed layout) then you should change this 		*/
/* symbol.																	*/
/* Internal note, this symbol is defined in edit/ets/ets_api.c.				*/
#define ETSC_COMPILATION_UNIT_RELEASE This_File_Was_Compiled_With_ETS_Release_12_0

typedef void	(*EtsT_V_Proc) (void);

extern void 		ETSC_COMPILATION_UNIT_RELEASE (void);

#define EtsC_Infinity INT_MAX
#define EtsC_Negative_Infinity INT_MIN

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#if !defined (OPD_CORE_INTERNAL) && !defined (OPD_DES)

/* This is outside of 'extern "C" { }' since 'static' and 'extern' are	*/
/* mutually exclusive and thus causes warnings by a good C++ compiler	*/
static 
/* Adding this piece to avoid getting a warning from gcc/g++ */
#if defined (__GNUC__)
const
#endif
EtsT_V_Proc  Refs_Ets_Release_Specific_Funcs [1] =  { ETSC_COMPILATION_UNIT_RELEASE };

#endif

/* Allow the app. programmer to include just this one file */
#ifdef OPD_DES
/* Simulation kernel implements some ETS APIs */
#include "p_ets.h"

#else
/* GUI */
#ifndef HDR_ETS_CLIENT_H
#include "ets_client.h"
#endif
#ifndef HDR_ETS_API_ICON_H
#include "ets_api_icon.h"
#endif
#ifndef HDR_ETS_API_MODEL_H
#include "ets_api_model.h"  /* includes ets_api_obj.h */
#endif
#ifndef HDR_ETS_API_NT_H
#include "ets_api_nt.h"
#endif
#ifndef HDR_ETS_API_NT_SWIZ_H
#include "ets_api_nt_swiz.h"
#endif
#ifndef HDR_ETS_API_TOPO_H
#include "ets_api_topo.h"
#endif
#ifndef HDR_ETS_API_EXTD_ATTR_H
#include "ets_api_extd_attr.h"
#endif
#ifndef HDR_ETS_API_PBAR_H
#include "ets_api_pbar.h"
#endif
#ifndef HDR_ETS_API_OBJ_DBOX_H
#include "ets_api_obj_dbox.h"
#endif
#ifndef HDR_ETS_API_TOOL_H
#include "ets_api_tool.h"
#endif
#ifndef HDR_ETS_API_HTML_H
#include "ets_api_html.h"
#endif
#ifndef HDR_ETS_API_TIM_H
#include "ets_api_tim.h"
#endif
#ifndef HDR_ETS_API_EDIT_PAD_H
#include "ets_api_edit_pad.h"
#endif
#ifndef HDR_ETS_API_TRAJ_H
#include "ets_api_traj.h"
#endif

/* The following header files are only available to users of the  */
/* OPNET Developers' Kit.  If during compilation, you get an      */
/* error indicating that one of the following header files is not */
/* found, you should remove the "-DOP_ODK_APIS" directive from    */
/* the "comp_flags" and "comp_flags_cpp" preferences.             */
#if defined (OP_ODK_APIS)

#ifndef HDR_ETS_API_NT_CBACK_H
#include "ets_api_nt_cback.h"
#endif
#ifndef HDR_ETS_API_PJ_H
#include "ets_api_pj.h"
#endif
#ifndef HDR_ETS_API_PDF_H
#include "ets_api_pdf.h"
#endif
#ifndef HDR_ETS_API_PROGRAM_LAUNCH_H
#include "ets_api_program_launch.h"
#endif
#ifndef HDR_ETS_API_STATE_H
#include "ets_api_state.h"
#endif
#ifndef HDR_ETS_API_COMMAND_EXEC_H
#include "ets_api_command_exec.h"
#endif
#ifndef HDR_ETS_PSTATE_H
#include "ets_pstate.h"
#endif
#ifndef HDR_ETS_API_AN_PANEL_H
#include "ets_api_an_panel.h"
#endif
#ifndef HDR_ETS_API_HTTP_H
#include "ets_api_http.h"
#endif
#ifndef HDR_ETS_API_LAYOUT_H
#include "ets_api_layout.h"
#endif
#ifndef HDR_ETS_API_XML_H
#include "ets_api_xml.h"
#endif
#ifndef HDR_ETS_API_VNE_H
#include "ets_api_vne.h"
#endif
#ifndef HDR_ETS_API_GUI_H
#include "ets_api_gui.h"
#endif
#ifndef HDR_ETS_API_CTL_DOM_H
#include "ets_api_ctl_dom.h"
#endif
#ifndef HDR_ETS_API_LOG_H
#include "ets_api_log.h"
#endif
#ifndef HDR_ETS_API_UNDO_H
#include "ets_api_undo.h"
#endif
#ifndef HDR_ETS_API_VIEW_H
#include "ets_api_view.h"
#endif
#ifndef HDR_ETS_API_VIEW_LOGICAL_H
#include "ets_api_view_logical.h"
#endif
#ifndef HDR_ETS_API_HCON_H
#include "ets_api_hcon.h"
#endif
#ifndef HDR_ETS_API_MA_H
#include "ets_api_ma.h"
#endif
#ifndef HDR_ETS_API_MA_DBOX_H
#include "ets_api_ma_dbox.h"
#endif
#ifndef HDR_ETS_API_SHAPESET_H
#include "ets_api_shapeset.h"
#endif
#ifndef HDR_ETS_NT_OBJ_IMPORT_H
#include "ets_nt_obj_import.h"
#endif
#ifndef HDR_ETS_SELFDESC_H
#include "ets_selfdesc.h"
#endif
#ifndef HDR_ETS_API_AUTO_H
#include "ets_api_auto.h"
#endif
#ifndef HDR_ETS_API_SHOWCASE_H
#include "ets_api_showcase.h"
#endif
#endif /* #if defined (OP_ODK_APIS) */

#endif /* !OPD_DES */

#endif /* #ifndef HDR_ETS_API_H */





