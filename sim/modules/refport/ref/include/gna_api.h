/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_api.h (3506 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* gna_api.h: Definitions and declarations for */
/* interfacing to GNA model suite.             */

/****************************************/
/*		  Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	   7255 Woodmont Av., Suite 250   	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*	       All Rights Reserved.		    */
/****************************************/

#ifndef _GNA_API_H_
#define _GNA_API_H_

#if defined (__cplusplus)
extern "C" {
#endif

/***** Constants *****/
 
/* Interrupt code definitions.	*/
typedef enum GnaT_Intrpt_Codes
	{
	/* The close indication is used by the GNA client process to indicate to the manager that 	*/
    /* the session as closed.  Since the delivery mechanism is a remote interrupt, it is 		*/
    /* important that this code doesn't conflict with any of the indication codes used by TPAL.	*/
    /* The close request is sent from the manager to the client, and an abort indication is		*/
    /* returned.																				*/
	GNAC_IND_SESS_CLOSED		= 1,
	GNAC_REQ_SESS_ABORT			= 2,
	GNAC_IND_SESS_ABORTED		= 3,
	GNAC_IND_SESS_OPEN_FAILED	= 6,

	/* The Transaction complete indication is sent by the last destination node in the transac.	*/
    /* This is sent to the originator so that it can schedule the next session's start time		*/
	GNAC_TRANS_COMP_IND			= 4,
	GNAC_MODEL_REQUEST_TIME		= 5
	} GnaT_Intrpt_Codes;

/* This number gives an offset for applications for which no standard	*/
/* port numbers are defined (e.g., HTTP uses 80, Ftp uses 25, whereas	*/
/* Custom uses a port number defined by this file using the base offset	*/
#define GNAC_PORT_BASE  		100

/* Application names. */
#define GNAC_APP_ACE			"ACE Task"
#define GNAC_APP_CUST			"Custom Application"
#define GNAC_APP_DB_QUERY		"DB Query Application"
#define GNAC_APP_DB_ENTRY		"DB Entry Application"
#define GNAC_APP_EMAIL			"Email"
#define GNAC_APP_FTP			"Ftp"
#define GNAC_APP_HTTP			"Http"
#define GNAC_APP_PRINT			"Print"
#define GNAC_APP_RLOGIN			"Remote Login"
#define GNAC_APP_VIDEO			"Video Conferencing"
#define GNAC_APP_VOICE			"Voice"

/* Indicate if the session being opened is passive or active 	*/
typedef enum GnaT_Session_Type
	{
	GNAC_SESSION_TYPE_ACTIVE	= 1,
	GNAC_SESSION_TYPE_PASSIVE	= 2
	} GnaT_Session_Type;

/* Message Identifiers */
#define GNAC_SETUP					201
#define GNAC_CONNECT				202




/* Enumerated constants for different GNA application types.	*/
typedef enum GnaT_Application_Name
	{
	GnaC_App_Custom_Application,
	GnaC_App_Database_Entry,
	GnaC_App_Database_Query,
	GnaC_App_Email,
	GnaC_App_Ftp,
	GnaC_App_Http,
	GnaC_App_Print,
	GnaC_App_Remote_Login,
	GnaC_App_Video_Conferencing,
	GnaC_App_Voice
	} GnaT_Application_Name;

/* Enumerated constants for different GNA application types.	*/
typedef enum GnaT_Application_Type
	{
	GnaC_App_Type_Custom_Application,
	GnaC_App_Type_Database,
	GnaC_App_Type_Email_Send,
	GnaC_App_Type_Email_Recv,
	GnaC_App_Type_Ftp_Get,
	GnaC_App_Type_Ftp_Put,
	GnaC_App_Type_Http,
	GnaC_App_Type_Print,
	GnaC_App_Type_Remote_Login,
	GnaC_App_Type_Video_Conferencing,
	GnaC_App_Type_Voice,
	GnaC_App_Type_Ace
	} GnaT_Application_Type;

/* GnaT_App: enumerate all applications base on the port numbers. */
typedef enum
	{
	Ftp = 20, 
	Rlogin = 23, 
	Email = 25, 
	Http = 80, 
	Video = GNAC_PORT_BASE, 
	Database, 
	Print, 
	Cust_App, 	
	Voice, 
	Voice_Multicast 
	} GnaT_App;

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* !defined _GNA_API_H_ */

