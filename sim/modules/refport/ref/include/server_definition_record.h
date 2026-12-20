/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/server_definition_record.h (1315 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/****************************************/
/*        Copyright (c) 2003-2008       */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/* File: server_definition_record.h										*/
/* The header file is used by both the ETS and DES code, and defines	*/
/* the contents of a line in the server definition file					*/


#ifndef HDR_SERVER_DEFINITION_RECORD_H
#define HDR_SERVER_DEFINITION_RECORD_H

#define	ADV_SERVER_DEFINITIONS_GDF_FILE			"adv_server_definitions"
#define	ADV_SERVER_DEFINITIONS_GDF_FILE_W_EXTN	"adv_server_definitions.gdf"


/* A benchmark is defined by the job class of the benchmark and how 	*/
/* the system performed for that job class								*/
typedef struct
	{
	char *		job_class_ptr;
	double		performance;
	} Benchmark;

/* Structure that defines the new attributes of a server definition	*/
typedef struct
	{
	char * 		server_name_ptr;
	char * 		server_mfr_ptr;
	int			cpu_count;
	char * 		cpu_mfr_ptr;
	char * 		cpu_type_ptr;
	double		cpu_speed; /* in MHz	*/
	char *		default_os_ptr;
	int			num_benchmarks;
	Benchmark *	benchmarks_ptr;
	} SceT_New_Server_Definition;


#endif
