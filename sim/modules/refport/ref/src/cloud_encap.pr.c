/* PROVENANCE: the reference's own process model x25/cloud_encap.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m cloud_encap -mod_dirs C:\Users\Docker\nlgen_pr
 * (26429 bytes, 752 lines as generated; sha256 8d497d52103dc6c056acaf882ab827ac314e5a35ab18b5a468fe8e0c3ce16c11).
 * The installation ships this model as a .pr.m only. Manifest row: model `cloud_encap` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: cloud_encap.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char cloud_encap_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA5C 6B2AFA5C 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/****************************************/
/*		Copyright (c) 1987-1992			*/
/*			by MIL 3, Inc.				*/
/*		(A Delaware Corporation)		*/
/*	3400 International Drive,  N.W.		*/
/*		Washington, D.C., U.S.A.		*/
/*			All Rights Reserved.		*/
/****************************************/

#include "osi_n_prims.h"
#include "x25_defs.h"

#define CLOUD_ENCAP_INSTRM_DCE			0
#define CLOUD_ENCAP_OUTSTRM_DCE			0
#define CLOUD_ENCAP_INSTRM_NETWORK		1
#define CLOUD_ENCAP_OUTSTRM_NETWORK		1

#define FROM_DCE		(op_intrpt_strm () == CLOUD_ENCAP_INSTRM_DCE)
#define FROM_NETWORK	(op_intrpt_strm () == CLOUD_ENCAP_INSTRM_NETWORK)

/* Data Structure for statistic collection. */
typedef struct
	{
	double      sample_sum;
	double      sample_sq_sum;
	double      sample_count;
	} X25T_Stat_Data;

/* Global statistics data structures. */
Boolean			x25_ete_data_init = OPC_FALSE;

/* Procedure declarations. */
void			x25_stat_data_init (X25T_Stat_Data * stat_data_ptr);
void			x25_stat_sample_add (X25T_Stat_Data * stat_data_ptr, double sample);
double			x25_stat_mean_obtain (X25T_Stat_Data * stat_data_ptr);
double			x25_stat_variance_obtain (X25T_Stat_Data * stat_data_ptr);

/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	X25T_Stat_Data	         		x25_ete_data_local                              ;
	X25T_Stat_Data	         		x25_ete_data_global                             ;
	Stathandle	             		global_ete_shandle                              ;
	Stathandle	             		global_ete_var_shandle                          ;
	Stathandle	             		ete_shandle                                     ;
	Stathandle	             		ete_var_shandle                                 ;
	} cloud_encap_state;

#define x25_ete_data_local      		op_sv_ptr->x25_ete_data_local
#define x25_ete_data_global     		op_sv_ptr->x25_ete_data_global
#define global_ete_shandle      		op_sv_ptr->global_ete_shandle
#define global_ete_var_shandle  		op_sv_ptr->global_ete_var_shandle
#define ete_shandle             		op_sv_ptr->ete_shandle
#define ete_var_shandle         		op_sv_ptr->ete_var_shandle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	cloud_encap_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((cloud_encap_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

void
x25_stat_data_init (X25T_Stat_Data * stat_data_ptr)
	{  
	/** This procedure intializes the statistics data	**/
	/**	collection data structure. 						**/
	FIN (x25_stat_data_init (stat_data_ptr));

	/*	Initialize the data structure.					*/
	stat_data_ptr->sample_sum = 0.0;
	stat_data_ptr->sample_sq_sum = 0.0;
	stat_data_ptr->sample_count = 0.0;
       
	FOUT;
	}    


void     
x25_stat_sample_add (X25T_Stat_Data * stat_data_ptr, double sample)
	{  
	/** This procedure adds a sample to the statistical	**/
	/**	data.											**/
	FIN (x25_stat_sample_add (stat_data_ptr, sample));

	/*	Add the sample.									*/
	stat_data_ptr->sample_sum += sample;
	stat_data_ptr->sample_sq_sum += (sample * sample);
	stat_data_ptr->sample_count++;
       
	FOUT;
	}
       
double 
x25_stat_mean_obtain (X25T_Stat_Data * stat_data_ptr)
	{  
	double				mean_value;
 
	/**	This procedure returns the mean value.			**/
	FIN (x25_stat_mean_obtain (stat_data_ptr));
       
	/*	If the sample count is 0, the mean is undefined	*/
	/*	Otherwise, it is the sample sum divided by the	*/
	/*	sample count.									*/
	if (stat_data_ptr->sample_count == 0.0)
		mean_value = OPC_DBL_INVALID;
	else
		mean_value = stat_data_ptr->sample_sum / stat_data_ptr->sample_count;
 
	FRET (mean_value);
	}
       
 
double 
x25_stat_variance_obtain (X25T_Stat_Data * stat_data_ptr)
 	{  
	double				mean_value;
	double				variance_value;
       
	/**	This procedure returns the variance value.		**/
	FIN (x25_stat_variance_obtain (stat_data_ptr));
       
	/*	If the sample count is 0, the variance is not	*/
	/*	defined. Else, it is the computed as the mean	*/
	 /*	of the squared sample minus the mean squared.	*/
	if (stat_data_ptr->sample_count == 0.0)
		variance_value = OPC_DBL_INVALID;
	else
		{
		mean_value = stat_data_ptr->sample_sum / stat_data_ptr->sample_count;
		variance_value = (stat_data_ptr->sample_sq_sum / stat_data_ptr->sample_count) -
																(mean_value * mean_value);
 		}
 
	/*	Since very similar sample values may generate	*/
	/*	round off errors that make the variance very	*/
	/*	close to 0.0, but negative, check for this		*/
	/*	condition and set the variance to 0.0.  As a	*/
	/*	sanity check, only set the variance to 0.0 if	*/
	/*	it is very close to 0.0.						*/
	if ((variance_value < 0.0) && (variance_value > -1E-12))
		variance_value = 0.0;
 
	FRET (variance_value);
	}

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void cloud_encap (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_cloud_encap_init (int * init_block_ptr);
	void _op_cloud_encap_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_cloud_encap_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_cloud_encap_alloc (VosT_Obtype, int);
	void _op_cloud_encap_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
cloud_encap (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (cloud_encap ());

		{
		/* Temporary Variables */
		Packet *	net_pkptr;
		Packet *	pkptr;
		int			primitive;
		char		*src_addr;
		char		*dest_addr;
		char		*loc_app_name;
		char		*rem_app_name;
		int			d_bit;
		int			m_bit;
		int			q_bit;
		int			tag;
		Ici*		iciptr;
		
		char		name[32];
		
		double		ete_delay;
		/* End of Temporary Variables */


		FSM_ENTER ("cloud_encap")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (ENCAP) enter executives **/
			FSM_STATE_ENTER_FORCED (0, "ENCAP", state0_enter_exec, "cloud_encap [ENCAP enter execs]")
				FSM_PROFILE_SECTION_IN ("cloud_encap [ENCAP enter execs]", state0_enter_exec)
				{
				/* Obtain a packet arriving from the DCE. */
				pkptr = op_pk_get (CLOUD_ENCAP_INSTRM_DCE);
				if (pkptr == OPC_NIL)
					x25_fatal_error ("Unable to get packet from DCE.");
				
				/* Create a network format packet and encapsulate	*/
				/* the new arrival within its data field.			*/
				net_pkptr = op_pk_create_fmt ("cloud_pk");
				if (net_pkptr == OPC_NIL ||
					op_pk_nfd_set (net_pkptr, "data", pkptr) == OPC_COMPCODE_FAILURE)
					{
					x25_fatal_error ("Unable to create or initialize network format packet.");
					}
				
				/* Get the ICI associated with the new arrival. */
				iciptr = op_intrpt_ici ();
				
				/* Extract the addressing information from the	*/
				/* ICI and insert it into the network packet.	*/
				if (iciptr == OPC_NIL ||
					op_ici_attr_get (iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE)
					{
					x25_fatal_error ("Unable to get primitive from ICI.");
					}
				op_ici_format (iciptr, name);
				d_bit = 0;
				m_bit = 0;
				q_bit = 0;
				tag = 0;
				
				if (strcmp (name, "x25_connect") == 0)
					{
					switch (primitive)
						{
						case OSIC_N_CONNECT_REQUEST:
						case OSIC_N_CONNECT_INDICATION:
							{
							if (op_ici_attr_get (iciptr, "calling addr", &src_addr) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_get (iciptr, "called addr", &dest_addr) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_get (iciptr, "calling addr app", &loc_app_name) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_get (iciptr, "called addr app", &rem_app_name) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_get (iciptr, "receipt confirmation", &d_bit) == OPC_COMPCODE_FAILURE)
								{
								x25_fatal_error ("Unable to get address information from ICI.");
								}
							break;
							}
						case OSIC_N_CONNECT_RESPONSE:
						case OSIC_N_CONNECT_CONFIRM:
							{
							if (op_ici_attr_get (iciptr, "called addr", &src_addr) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_get (iciptr, "calling addr", &dest_addr) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_get (iciptr, "called addr app", &loc_app_name) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_get (iciptr, "calling addr app", &rem_app_name) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_get (iciptr, "receipt confirmation", &d_bit) == OPC_COMPCODE_FAILURE)
								{
								x25_fatal_error ("Unable to get address information from ICI.");
								}
							break;
							}
						default:
							{
							x25_fatal_error ("cloud_encap(ENCAP): Unknown primitive in x25_connect ICI");
							}
						}
					}
				else if (strcmp (name, "x25_data") == 0)
					{
					if (op_ici_attr_get (iciptr, "src address", &src_addr) == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (iciptr, "dest address", &dest_addr) == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (iciptr, "src address app", &loc_app_name) == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (iciptr, "dest address app", &rem_app_name) == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (iciptr, "confirmation tag", &tag) == OPC_COMPCODE_FAILURE)
						{
						x25_fatal_error ("Unable to get information from ICI.");
						}
					}
				else
					{
					if (op_ici_attr_get (iciptr, "src address", &src_addr) == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (iciptr, "dest address", &dest_addr) == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (iciptr, "src address app", &loc_app_name) == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (iciptr, "dest address app", &rem_app_name) == OPC_COMPCODE_FAILURE)
						{
						x25_fatal_error ("Unable to get address information from ICI.");
						}
					}
				
				if (op_pk_nfd_set (net_pkptr, "primitive", primitive) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_set (net_pkptr, "source", src_addr, op_prg_mem_copy_create, op_prg_mem_free, (strlen (src_addr) + 1)) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_set (net_pkptr, "destination", dest_addr, op_prg_mem_copy_create, op_prg_mem_free, (strlen (dest_addr) + 1)) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_set (net_pkptr, "source app name", loc_app_name, op_prg_mem_copy_create, op_prg_mem_free, (strlen (loc_app_name) + 1)) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_set (net_pkptr, "dest app name", rem_app_name, op_prg_mem_copy_create, op_prg_mem_free, (strlen (rem_app_name) + 1)) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_set (net_pkptr, "D bit", d_bit) == OPC_COMPCODE_FAILURE )
					{
					x25_fatal_error ("Unable to set fields in packet.");
					}
				if (d_bit)
					{
					if (op_pk_nfd_set (net_pkptr, "confirm tag", tag) == OPC_COMPCODE_FAILURE)
						x25_fatal_error ("Unable to set confirmation tag field in packet.");
					}
				
				/* Discard the ICI. */
				op_ici_destroy (iciptr);
				
				/* Send the new network packet off to the network. */
				op_pk_send (net_pkptr, CLOUD_ENCAP_OUTSTRM_NETWORK);
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (ENCAP) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "ENCAP", "cloud_encap [ENCAP exit execs]")


			/** state (ENCAP) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "ENCAP", "WAIT", " ", "cloud_encap [ENCAP -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (DECAP) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "DECAP", state1_enter_exec, "cloud_encap [DECAP enter execs]")
				FSM_PROFILE_SECTION_IN ("cloud_encap [DECAP enter execs]", state1_enter_exec)
				{
				/* Obtain a packet arriving from the network layer */
				net_pkptr = op_pk_get (CLOUD_ENCAP_INSTRM_NETWORK);
				if (net_pkptr == OPC_NIL)
					x25_fatal_error ("Unable to get packet from input stream.");
				
				/* Decapsulate the transport level data which it contains. */
				if (op_pk_nfd_get (net_pkptr, "data", &pkptr) == OPC_COMPCODE_FAILURE)
					x25_fatal_error ("Unable to get data from received packet.");
				
				/* Extract the addressing information. */
				if (op_pk_nfd_get (net_pkptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (net_pkptr, "source", &src_addr) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (net_pkptr, "destination", &dest_addr) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (net_pkptr, "source app name", &loc_app_name) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (net_pkptr, "dest app name", &rem_app_name) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (net_pkptr, "D bit", &d_bit) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (net_pkptr, "M bit", &m_bit) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (net_pkptr, "Q bit", &q_bit) == OPC_COMPCODE_FAILURE)
					{
					x25_fatal_error ("Unable to get address information from received packet.");
					}
				
				/* Forward the data to the DCE. */
				/* Pass the source address information in an accompanying ICI. */
				switch (primitive)
					{
					case OSIC_N_CONNECT_INDICATION:
						{
						iciptr = op_ici_create ("x25_connect");
						if (iciptr == OPC_NIL ||
							op_ici_attr_set (iciptr, "primitive", primitive) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "calling addr", src_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "called addr", dest_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "calling addr app", loc_app_name) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "called addr app", rem_app_name) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "receipt confirmation", d_bit) == OPC_COMPCODE_FAILURE)
							{
							x25_fatal_error ("Unable to create or initialize connect indication ICI.");
							}
						break;
						}
					case OSIC_N_CONNECT_CONFIRM:
						{
						iciptr = op_ici_create ("x25_connect");
						if (iciptr == OPC_NIL ||
							op_ici_attr_set (iciptr, "primitive", primitive) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "called addr", src_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "calling addr", dest_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "called addr app", loc_app_name) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "calling addr app", rem_app_name) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "receipt confirmation", d_bit) == OPC_COMPCODE_FAILURE)
							{
							x25_fatal_error ("Unable to create or initialize connect indication ICI.");
							}
						break;
						}
					case OSIC_N_DATA_INDICATION:
					case OSIC_N_DATA_ACK_INDICATION:
						{
						iciptr = op_ici_create ("x25_data");
						if (iciptr == OPC_NIL ||
							op_ici_attr_set (iciptr, "primitive", primitive) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "src address", src_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "dest address", dest_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "src address app", loc_app_name) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "dest address app", rem_app_name) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "confirmation request", d_bit) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "qualifier bit", q_bit) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "more bit", m_bit) == OPC_COMPCODE_FAILURE)
							{
							x25_fatal_error ("Unable to create or initialize data or acknowledgement indication ICI.");
							}
						if (d_bit)
							{
							if (op_pk_nfd_get (net_pkptr, "confirm tag", &tag) == OPC_COMPCODE_FAILURE)
								x25_fatal_error ("Unable to get confirm tag field from packet.");
							if (op_ici_attr_set (iciptr, "confirmation tag", tag) == OPC_COMPCODE_FAILURE)
								x25_fatal_error ("Unable to set confirmation tag in ICI.");
							}
						break;
						}
				
					case OSIC_N_RESET_INDICATION:
					case OSIC_N_DISCONNECT_INDICATION:
						{
						iciptr = op_ici_create ("x25_reset");
						if (iciptr == OPC_NIL ||
							op_ici_attr_set (iciptr, "primitive", primitive) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "src address", src_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "dest address", dest_addr) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "src address app", loc_app_name) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "dest address app", rem_app_name) == OPC_COMPCODE_FAILURE ||
						/*These values might be extracted from additional fields in an			*/
						/*extended network format packet; for our purposes, it is sufficient	*/
						/* to use the values which indicate a network originated reset.			*/
							op_ici_attr_set (iciptr, "originator", 0) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_set (iciptr, "reason", 241) == OPC_COMPCODE_FAILURE)
							{
							x25_fatal_error ("Unable to create or initialize reset/disconnect ICI.");
							}
				
						break;
						}
				
					default:
						{
						x25_fatal_error ("cloud_encap(DECAP): Unimplemented primitive");
						/* will not return */
						}
					}
				
				op_ici_install (iciptr);
				op_pk_send (pkptr, CLOUD_ENCAP_OUTSTRM_DCE);
				
				/*	Calculate the ETE delay.						*/
				ete_delay = op_sim_time () - op_pk_creation_time_get (net_pkptr);
				x25_stat_sample_add (&x25_ete_data_global, ete_delay);
				x25_stat_sample_add (&x25_ete_data_local, ete_delay);
				
				/*	Write global ETE statistics.					*/
				op_stat_write (global_ete_shandle, ete_delay);
				op_stat_write (global_ete_var_shandle, x25_stat_variance_obtain (&x25_ete_data_global));
				
				/*	Write local ETE statistics.						*/
				op_stat_write (ete_shandle, ete_delay);
				op_stat_write (ete_var_shandle, x25_stat_variance_obtain (&x25_ete_data_local));
				
				/* Discard the network packet.						*/
				op_pk_destroy (net_pkptr);
				
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (DECAP) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "DECAP", "cloud_encap [DECAP exit execs]")


			/** state (DECAP) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "DECAP", "WAIT", " ", "cloud_encap [DECAP -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (WAIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "WAIT", state2_enter_exec, "cloud_encap [WAIT enter execs]")
				FSM_PROFILE_SECTION_IN ("cloud_encap [WAIT enter execs]", state2_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"cloud_encap")


			/** state (WAIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "WAIT", "cloud_encap [WAIT exit execs]")


			/** state (WAIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("cloud_encap [WAIT trans conditions]", state2_trans_conds)
			FSM_INIT_COND (FROM_DCE)
			FSM_TEST_COND (FROM_NETWORK)
			FSM_TEST_LOGIC ("WAIT")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "FROM_DCE", "", "WAIT", "ENCAP", " ", "cloud_encap [WAIT -> ENCAP : FROM_DCE / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "FROM_NETWORK", "", "WAIT", "DECAP", " ", "cloud_encap [WAIT -> DECAP : FROM_NETWORK / ]")
				}
				/*---------------------------------------------------------*/



			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (3, "INIT", "cloud_encap [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("cloud_encap [INIT enter execs]", state3_enter_exec)
				{
				/**	At the begin simulation time, initialize the statistic	**/
				/**	collection variables.									**/
				
				/*	Obtain a global statistic handle for ete delay 			*/
				/*	statistic.												*/
				global_ete_shandle = op_stat_reg ("X25.End to End Delay (sec)", 
													OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
				/*	Obtain a global statistic handle for ete delay			*/
				/*	variation statistic.									*/
				global_ete_var_shandle = op_stat_reg ("X25.End to End Delay Variation",
													OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
				/*	Register local statistics.								*/
				ete_shandle = op_stat_reg ("X25.End to End Delay (sec)",
													OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				ete_var_shandle = op_stat_reg ("X25.End to End Delay Variation (sec)",
													OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/*	If required, initialize the global data collection		*/
				/*	data structure.											*/
				if (x25_ete_data_init == OPC_FALSE)
					{
					x25_stat_data_init (&x25_ete_data_global);
					x25_ete_data_init = OPC_TRUE;
					}
				
				/*	Initialize the local data collection data structure.	*/
				x25_stat_data_init (&x25_ete_data_local);
				
				/*	Write the initial ETE statistics values.				*/
				op_stat_write (global_ete_shandle, 0.0);
				op_stat_write (global_ete_var_shandle, 0.0);
				op_stat_write (ete_shandle, 0.0);
				op_stat_write (ete_var_shandle, 0.0);
				
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "INIT", "cloud_encap [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "INIT", "WAIT", "tr_22", "cloud_encap [INIT -> WAIT : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (3,"cloud_encap")
		}
	}




void
_op_cloud_encap_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_cloud_encap_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_cloud_encap_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_cloud_encap_svar function. */
#undef x25_ete_data_local
#undef x25_ete_data_global
#undef global_ete_shandle
#undef global_ete_var_shandle
#undef ete_shandle
#undef ete_var_shandle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_cloud_encap_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_cloud_encap_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (cloud_encap)",
		sizeof (cloud_encap_state));
	*init_block_ptr = 6;

	FRET (obtype)
	}

VosT_Address
_op_cloud_encap_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	cloud_encap_state * ptr;
	FIN_MT (_op_cloud_encap_alloc (obtype))

	ptr = (cloud_encap_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "cloud_encap [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_cloud_encap_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	cloud_encap_state		*prs_ptr;

	FIN_MT (_op_cloud_encap_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (cloud_encap_state *)gen_ptr;

	if (strcmp ("x25_ete_data_local" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->x25_ete_data_local);
		FOUT
		}
	if (strcmp ("x25_ete_data_global" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->x25_ete_data_global);
		FOUT
		}
	if (strcmp ("global_ete_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ete_shandle);
		FOUT
		}
	if (strcmp ("global_ete_var_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ete_var_shandle);
		FOUT
		}
	if (strcmp ("ete_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_shandle);
		FOUT
		}
	if (strcmp ("ete_var_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_var_shandle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

