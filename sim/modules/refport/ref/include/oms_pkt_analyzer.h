/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_pkt_analyzer.h (3590 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of tr/tr_mac_op_v2.pr.c.
 */
/* oms_pkt_analyzer.h: Definitions and declarations	*/
/* for supporting packet analysis (sniffing).		*/

/****************************************/
/*		Copyright (c) 1986-2008			*/
/*	   by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*		   All Rights Reserved.			*/
/****************************************/

#ifndef _oms_pkt_analyzer_h_
#define _oms_pkt_analyzer_h_

/***** Include files *****/

#include <opnet.h>
#include <stdio.h>
#include <oms_tan.h>
#include <ip_addr_v4.h>
#include <ip_dgram_sup.h>
#include <tcp_seg_sup.h>
#include <udp_dgram_sup.h>
#include <ip_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** Symbolic constants/Macros *****/

/* A flag to indicate that packets with this flag set	*/
/* will not be recorded by the packet analyzers.		*/
#define	OMSC_PKT_ANALYZER_NOT_RECORD_FLAG		30

/***** Data Structures *****/

/** OmsT_Pkt_Filter_Info: Filtering information used to	**/
/** select packets for further analysis.				**/
typedef struct
	{
	int						protocol;			/* Protocol of the packet.              */
	InetT_Address			source_ip_address;	/* Source IP address of the packet.     */
	InetT_Address			dest_ip_address;	/* Destination IP address of the packet */
	int						source_port;		/* Source port number.                  */
	int						destination_port;	/* Destination port number.             */
	} OmsT_Pkt_Filter_Info;

/** OmsT_Pkt_Analysis_FileMap: Mapping to contain filename and FILE* mapping.	**/
typedef struct
	{
	char*		file_name;		/* File name.		*/
	FILE*		file_ptr;		/* File pointer.	*/

	/* Package maintained fields	*/
	double		last_capture_time;	/* Time at which last packet was	*/
									/* captured.						*/
	int			frame_number;		/* Number of frames captured.		*/
	} OmsT_Pkt_Analysis_FileMap;


/** OmsT_Pkt_Analyzer_Rec: Used to store information about	**/
/** use specifications on what needs to be captured.		**/
typedef struct
	{
	/* User Specified fields		*/
	double					start_time;			/* Time at which capture begins.	*/
	double					stop_time;			/* Time at which capture stops.		*/
	OmsT_Pkt_Filter_Info	filtering_info;		/* Information using which packets	*/
												/* will be filtered.				*/
	OmsT_Pkt_Analysis_FileMap* file_map_ptr;    /* Capture file structure		    */
	} OmsT_Pkt_Analyzer_Rec;


/** OmsT_Pkt_Analyzer_Info: Overall packet analysis specification.	**/
typedef struct
	{
	int						num_specifications;	/* Number of specifications.	*/
	OmsT_Pkt_Analyzer_Rec*	analysis_rec_ptr;	/* Specifiaction details.		*/
	} OmsT_Pkt_Analyzer_Info;



/** Function declaration.	**/

OMSC_EXPORT OmsT_Pkt_Analyzer_Info*		oms_pkt_analyzer_info_parse (Objid mod_objid, const char* attr_name);
OMSC_EXPORT OmsT_Pkt_Analysis_FileMap*	oms_pkt_analyzer_file_open (const char* filename, Objid node_objid);
OMSC_EXPORT void						oms_pkt_analyzer_info_capture (OmsT_Pkt_Analyzer_Info* pkt_analyzer_info, int protocol_type, Packet* pkptr);
OMSC_EXPORT void						oms_pkt_analyzer_ip_dgram_info_capture (OmsT_Pkt_Analyzer_Info* pkt_analyzer_info_ptr, Packet* ip_dgram_pkptr);
OMSC_EXPORT Boolean						oms_pkt_analyzer_update_information (OmsT_Pkt_Analyzer_Info* pkt_analyzer_info_ptr, int file_index,
										int protocol_str, InetT_Address source_address, InetT_Address dest_address, int source_port, int dest_port);
OMSC_EXPORT void						oms_pkt_analyzer_file_close (OmsT_Pkt_Analyzer_Info* pkt_analyzer_info_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _oms_pkt_analyzer_h_	*/
