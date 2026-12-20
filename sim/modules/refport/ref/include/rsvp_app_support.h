/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/rsvp_app_support.h (4123 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* rsvp_app_support.h: Definitions and 	*/
/* function declarations for the		*/
/* RSVP - Application model.			*/

/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _RSVP_APP_SUPPORT_H_
#define _RSVP_APP_SUPPORT_H_

#include "oms_data_def_ds_defs.h"
#include "rsvp.h"

#if defined (__cplusplus)
extern "C" {
#endif

#define RSVP_ANY_SENDER				-1
#define RSVP_TSPEC_FROM_PATH_MSG	-1
#define RSVP_INDEX_INVALID			-1

/* Enumerated constants for different GNA application types.	*/
typedef enum RsvpT_Application_Name
	{
	RsvpC_App_Custom_Application,
	RsvpC_App_Database,
	RsvpC_App_Email,
	RsvpC_App_Ftp,
	RsvpC_App_Http,
	RsvpC_App_Remote_Login,
	RsvpC_App_Video_Conferencing,
	RsvpC_App_Voice
	} RsvpT_Application_Name;


/* GnaT_Rsvp_Flowdescr. Represents traffic descriptors.												*/
typedef struct
	{
	RsvpT_Tspec*			tspec_ptr;					/* Traffic specification.					*/
	List*					sender_objid_list_ptr;		/* List of senders - their object IDs.		*/
	} GnaT_Rsvp_Flowdescr;


/* Gna_Rsvp_Profile_Params represents the RSVP profile parameters specified in Quality of Service 	*/
/* Configuration object. It is populated in the qos_attrib_definer process model.					*/
typedef struct
	{
	char*						profile_name;				/* Profile name.							*/
	double						threshold;					/* Threshold above which the reservation 	*/
															/* is to be made.							*/ 
	int							resv_style;					/* Reservation style requested for this 	*/
															/* reservation.								*/
	GnaT_Rsvp_Flowdescr* 		flowdescr_ptr;  			/* Specifies senders and corresponding		*/
															/* reservation parameters for the first		*/
															/* reservation try (after path message has	*/
															/* been received.							*/
	Boolean						retry_policy;				/* Specifies whether the node will reattempt*/
															/* reservation after the reservation failed.*/
	double						retry_timer;				/* Value of retry timer.					*/
	GnaT_Rsvp_Flowdescr*		retry_flowdescr_ptr;		/* Specifies senders and corresponding 		*/
															/* reservation parameters which should be 	*/
															/* used after the reservation fails.		*/
	} GnaT_Rsvp_Profile_Params;


/* GnaT_Rsvp_Config_Params represents the RSVP configuration specified in the Application			*/
/* Configuration Table and in RSVP Application Parameters passed to RSVP - Application interface 	*/
/* (tpal_intf_rsvp process model).																	*/
typedef struct
	{
	RsvpT_Tspec*			out_tspec_ptr;				/* Outgoing traffic definition.	Set only	*/
														/* on clients.								*/
	RsvpT_Tspec*			in_tspec_ptr;				/* Incoming traffic definition.	Set only	*/
														/* on clients.								*/
	List*					profile_list_ptr;			/* List of supported profiles. 				*/
	} GnaT_Rsvp_Config_Params;


/* GnaT_Rsvp_Profile_Tspec represents traffic specification profile. It is used to specify Tspec	*/
/* carried in Path messages as well as Flowspec carried in resv messages.							*/
typedef struct
	{
	char*					tspec_name;					/* Profile name.							*/
	RsvpT_Tspec*			tspec_ptr;					/* traffic specification.					*/
	} GnaT_Rsvp_Profile_Tspec;


/* Function to read RSVP profiles from the attributes. The functions are defined in rsvp_app_suppor.ex.c.*/
List*						rsvp_app_sup_profile_read (Objid own_id);

List*						rsvp_app_profile_list_get (List* profile_table_ptr, int	app_type);

void						rsvp_app_name_from_index (int app_index, char* name);

List*						rsvp_app_profile_list_from_name_get (List* profile_table_ptr,
										int app_name);

void						rsvp_app_log_init (void);

void						rsvp_app_no_tspec_profile_log (char* tspec_name);

void						rsvp_app_no_profile_log (char* profile_name);

void						rsvp_app_no_qos_config_object_log (void);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _RSVP_APP_SUPPORT_H_ */

