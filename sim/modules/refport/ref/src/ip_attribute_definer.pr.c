/* PROVENANCE: the reference's own process model ip/ip_attribute_definer.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m ip_attribute_definer -mod_dirs C:\Users\Docker\nlgen_pr
 * (29007 bytes, 847 lines as generated; sha256 7542f3f1cdecdfc454748484a8bfa31ae2aebaeb5c3e6e1e1232128a3380266f).
 * The installation ships this model as a .pr.m only. Manifest row: model `ip_attribute_definer` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: ip_attribute_definer.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ip_attribute_definer_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA39 6B2AFA39 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <math.h>
#include <string.h>
#include <opnet.h>
#include "oms_data_def.h"
#include "oms_pr.h"
#include "ip_notif_log_support.h"
#include "ip_pim_sm_support.h"

/* Enumerated constants with which the distribution names array */
/* is indexed. Note that the first four entries require two		*/
/* arguments for proper loading/outcomes. This categorization	*/
/* is later used to determine whether the specified PDFs have	*/
/* the correct number of input arguments. The PDFs are used to	*/
/* determine the ratio of compression that will be applied to	*/
/* IP datagrams.												*/
typedef enum IpaT_Pdf_Index 
	{
	IpaC_Pdf_Uniform,
	IpaC_Pdf_Erlang,
	IpaC_Pdf_Normal,
	IpaC_Pdf_Bernoulli,
	IpaC_Pdf_ChiSquare,
	IpaC_Pdf_Constant,
	IpaC_Pdf_Exponential,
	IpaC_Pdf_Poisson
	} IpaT_Pdf_Index;

/* Indicate the number of distribution available to choose from.*/
#define IPAC_NUM_DISTRIBUTIONS	8

static void 		attr_def_ip_compress_info_parse (const char* category_name);
static void			attr_def_ip_ping_info_parse (const char* category_name);
static void			attr_def_rp_info_parse (const char* category_name);
static void 		ip_attr_string_decompose (const char* pdf_args, double* pdf_arg0_ptr, double* pdf_arg1_ptr);
static void			ip_attr_warn (const char *msg);
static void			ip_attr_error (const char *msg);
static void			ip_attr_notification_log_init (void);
static void			ip_attr_distribution_arguments_error_log_write (const char pdf_name [64], double pdf_arg, 
						const char attribute1 [128], const char attribute2 [128]);
static void			attr_def_global_rte_table_export (const char* category_name);
static int			attr_def_exp_time_comp (const void* value1, const void* value2);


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
	Objid	                  		my_objid                                        ;	/* Object identifier of the surrounding module.  */
	Log_Handle	             		ip_attr_conf_log_handle                         ;	/* Simulation log handle for configuration related log messages.  */
	} ip_attribute_definer_state;

#define my_objid                		op_sv_ptr->my_objid
#define ip_attr_conf_log_handle 		op_sv_ptr->ip_attr_conf_log_handle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ip_attribute_definer_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ip_attribute_definer_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
attr_def_ip_compress_info_parse (const char* category_name)
	{
	Objid					compression_table_objid;
	int						num_comp_types;
	int						comp_type_index;
	Objid					comp_type_objid;
	char					temp_str [256];
	char					err_msg [256];
	IpT_Compression_Info*	comp_type_ptr;
	IpaT_Pdf_Index			pdf_index;
	char					pdf_name [128];
	char					pdf_args [128];
	double					pdf_arg0 = 0.0;
	double					pdf_arg1 = 0.0;

	/* Array of distribution names. The symbol maps in the process		*/
	/* models point to theindexof these distributions names. E.g. 		*/
	/* uniform is symbol mapped to 0 and poisson is mapped to 7.		*/
	static const char* IpaT_Pdf_Names [IPAC_NUM_DISTRIBUTIONS] =
    	{
   		"uniform",
    	"erlang",
   	 	"normal",
    	"bernoulli",
    	"chi_square",
    	"constant",
    	"exponential",
    	"poisson"
    	};

	/** This function parses the information defined in the compound	**/
	/** attribute IP Compression Information. It creates instances of 	**/
	/** the data structure 'compression_info', allocates memory for the	**/
	/** instances and stores the parsed information into them. Finally	**/
	/** it registers these compression information chunks into			**/
	/** attribute database to provide access to them for the network	**/
	/** objects. The registration to the database is done by passing	**/
	/** data structure pointers to the database to be strored under		**/
	/** certain category and entry names.								**/
	FIN (attr_def_ip_compress_info_parse (category_name));

	/* Get a handle to the compound attribute IP Compression Info. The	 */
	/* different compression schemes are defined under this attribute.	 */
	op_ima_obj_attr_get (my_objid, "IP Compression Information", &compression_table_objid);

	/* Determine the number of compression schemes.						 */
	num_comp_types = op_topo_child_count (compression_table_objid, OPC_OBJTYPE_GENERIC);

	/* Go over the list, parse each of them and finally register into	 */
	/* network-wide attribute database.									 */
	for (comp_type_index = 0; comp_type_index < num_comp_types; comp_type_index++)
		{
		/* Get a handle to the next row.								 */
		comp_type_objid = op_topo_child (compression_table_objid, OPC_OBJTYPE_GENERIC, comp_type_index);	

		/* Allocate memory to store the info about the current			 */
		/* scheme.														 */
		comp_type_ptr = (IpT_Compression_Info *) op_prg_mem_alloc (sizeof (IpT_Compression_Info));

		/* Read the information from the attribute and fill the data	 */
		/* structure. Start with the name of the scheme.				 */
		op_ima_obj_attr_get (comp_type_objid, "Name", temp_str);
		comp_type_ptr->name = (char *) op_prg_mem_alloc ( (strlen(temp_str)+1) * sizeof (char));
		strcpy (comp_type_ptr->name, temp_str);

		/* Get the compression method used in the scheme. Currently IP	 */
		/* IP module supports only three methods.						 */
		op_ima_obj_attr_get (comp_type_objid, "Compression Method", temp_str);
		if (strcmp (temp_str, "None") == 0) 
			comp_type_ptr->method = IpC_No_Compression;
		else if (strcmp (temp_str, "TCP/IP Header Compression") == 0) 
			comp_type_ptr->method = IpC_TCPIP_Header_Comp;
		else if (strcmp (temp_str, "Per-Interface Compression") == 0) 
			comp_type_ptr->method = IpC_Per_Interface_Comp;
		else if (strcmp (temp_str, "Per-Virtual Circuit Compression") == 0) 
			comp_type_ptr->method = IpC_Per_Virtual_Circuit_Comp;
		else
			{
			sprintf (err_msg, "Unknown Compression Method (%s) is defined under attribute IP Compression Info", temp_str);
			ip_attr_error (err_msg);
			}

		/* Obtain the attribute specifying the compression ratio PDF	 */
		/* arguments.													 */
		op_ima_obj_attr_get (comp_type_objid, "Compression Ratio", pdf_args);
		ip_attr_string_decompose (pdf_args, &pdf_arg0, &pdf_arg1);

		/* Obtain the attribute specifying the session rate distribution.*/
		op_ima_obj_attr_get (comp_type_objid, "Compression Ratio PDF", &pdf_index);

		/* Make sure that the returned value for the PDF index			 */
		/* corresponds to one of the valid distribution names.			 */
		if (pdf_index > IpaC_Pdf_Poisson )
			{
			ip_attr_warn ("Invalid distribution selected. Setting to constant distribution.");
			pdf_index = IpaC_Pdf_Constant;
			}

		/* Copy the corresponding pdf name into the pdf_name string,	 */
		/* the distribution to be loaded.								 */
		strcpy (pdf_name, IpaT_Pdf_Names [pdf_index]);

		/* For erlangian distributions the second argument, pdf_arg1,	 */
		/* has to be a positive integer. Check for the conformance to	 */
		/* this condition and generate a log message if necessary.		 */
		if ((pdf_index <= IpaC_Pdf_Normal) && (pdf_arg1 <= 0.0))
			{
			ip_attr_distribution_arguments_error_log_write (pdf_name, pdf_arg0, "Compression Ratio PDF", "Compression Ratio");

			/* Set the PDF to exponential as also posted in the log		 */
			/* message.													 */
			strcpy (pdf_name, "exponential");
			}

		/* Load the compression ratio distribution for future use.		 */
		comp_type_ptr->comp_ratio_dist_ptr = op_dist_load (pdf_name, pdf_arg0, pdf_arg1);

		/* Get the per bit delays for compression & decompression 		 */
		/* processes.													 */
		op_ima_obj_attr_get (comp_type_objid, "Compression Delay", &(comp_type_ptr->compression_delay));
		op_ima_obj_attr_get (comp_type_objid, "Decompression Delay", &(comp_type_ptr->decompression_delay));

		/* Finally register the data into network-wide database by		 */
		/* passing the pointer to the data structure. That makes this	 */
		/* information accesible for all other objects in the network,	 */
		/* whichever needs it; for instance all IP routers.				 */
		oms_data_def_entry_insert (category_name, comp_type_ptr->name, comp_type_ptr); 
		}

	FOUT;
	}

static void 	
ip_attr_string_decompose (const char* pdf_args, double* pdf_arg0_ptr, double* pdf_arg1_ptr)
	{
	double			pdf_arg0 = 0.0;
	double			pdf_arg1 = 0.0;

	/**	Decomposes the passed in string and returns its value			**/
	FIN (ip_attr_string_decompose (pdf_args, pdf_arg0_ptr, pdf_arg1_ptr));
	
	if (strchr (pdf_args, ' ') == OPC_NIL)
		{
		sscanf (pdf_args, "%lf", &pdf_arg0);
		}
	else
		{
		sscanf (pdf_args, "%lf %lf", &pdf_arg0, &pdf_arg1);
		}
	
	*pdf_arg0_ptr = pdf_arg0;
	*pdf_arg1_ptr = pdf_arg1;

	FOUT;
	}

static void
attr_def_ip_ping_info_parse (const char* category_name)
	{
	Objid					ping_info_objid;
	int						total_ping_patterns;
	int						i_th_ping_pattern;
	Objid					i_th_pattern_objid;
	IpT_Icmp_Ping_Pattern*	i_th_ping_pattern_info_ptr;
	char					pattern_name [256];
	Objid					ping_pattern_details_objid;
	Objid					details_objid;
	int						version;
	double					interval;
	int						pkt_size;
	int						count;
	double					timeout;
	Boolean					record_route;

	/** Parses attribute information defined for "IP Ping Information"	**/
	/** compound attribute. The parsed information is stored in data	**/
	/** structure (type IpT_Icmp_Ping_Pattern) and placed in the global	**/
	/** network database to provide access for different elements in	**/
	/** the network. The network database registry contains parameters	**/
	/** for each different ping patterns specified for the attribute.	**/
	FIN (attr_def_ip_ping_info_parse (category_name));

	/* Get a handle to the compound attribute IP Ping Information. The	*/
	/* different ping patterns are defined in this attribute.	 		*/
	op_ima_obj_attr_get (my_objid, category_name, &ping_info_objid);

	/* Determine the number of defined ping patterns.	*/
	total_ping_patterns = op_topo_child_count (ping_info_objid, OPC_OBJTYPE_GENERIC);

	/* Go over the list, parse each of them and finally register them	*/
	/* in the network-wide attribute database.							*/
	for (i_th_ping_pattern = 0; i_th_ping_pattern < total_ping_patterns; i_th_ping_pattern++)
		{
		/* Obtain the i_th specification.	*/
		i_th_pattern_objid = op_topo_child (ping_info_objid, OPC_OBJTYPE_GENERIC, i_th_ping_pattern);	

		/* Allocate memory to store the information about this pattern.	*/
		i_th_ping_pattern_info_ptr = (IpT_Icmp_Ping_Pattern *) op_prg_mem_alloc (sizeof (IpT_Icmp_Ping_Pattern));

		/* Read the information from the attribute and fill the data	 */
		/* structure. Start with the name of the scheme.				 */
		op_ima_obj_attr_get (i_th_pattern_objid, "Pattern", pattern_name);
		i_th_ping_pattern_info_ptr->name = (char *) op_prg_mem_alloc ((strlen (pattern_name) + 1) * sizeof (char));
		strcpy (i_th_ping_pattern_info_ptr->name, pattern_name);

		/* Obtain the attribute specifying the details for this pattern	*/
		op_ima_obj_attr_get (i_th_pattern_objid, "Details", &ping_pattern_details_objid);
		details_objid = op_topo_child (ping_pattern_details_objid, OPC_OBJTYPE_GENERIC, 0);	

		/* Obtain the attribute specifying the IP verison -- this is	*/
		/* the IP version to be used when generating ping packets.		*/
		op_ima_obj_attr_get (details_objid, "IP Version", &version);

		/* Obtain the attribute specifying the ping interval -- this is	*/
		/* the time between successive "ping" packet transmissions.		*/
		op_ima_obj_attr_get (details_objid, "Interval", &interval);

		/* Obtain the attribute specifying the packet size -- this is	*/
		/* packet size (in bytes) to be sent to the specified host.		*/
		op_ima_obj_attr_get (details_objid, "Packet Size", &pkt_size);

		/* Obtain the attribute specifying the count -- specifies the	*/
		/* number of "ping" packets (ICMP ECHO Requests) to be sent.	*/
		op_ima_obj_attr_get (details_objid, "Count", &count);

		/* Obtain the attribute specifying the ping timeout -- this is	*/
		/* the time time after which the sent "ping" requests is		*/
		/* considered lost, if no response has been received from the	*/
		/* specified host.												*/
		op_ima_obj_attr_get (details_objid, "Timeout", &timeout);

		/* Determine if the record route option has been set for this	*/
		/* pattern.														*/
		op_ima_obj_attr_get (details_objid, "Record Route", &record_route);

		/* Store the above specification for future use.	*/
		i_th_ping_pattern_info_ptr->version		 = (InetT_Addr_Family) version;
		i_th_ping_pattern_info_ptr->interval     = interval;
		i_th_ping_pattern_info_ptr->pkt_size     = pkt_size;
		i_th_ping_pattern_info_ptr->count        = count;
		i_th_ping_pattern_info_ptr->timeout      = timeout;
		i_th_ping_pattern_info_ptr->record_route = record_route;

		/* Now that we have all the information about this ping pattern	*/
		/* register the information in network-wide attribute database	*/
		/* by passing the pointer to the data structure. That makes		*/
		/* this information accesible for all other objects in the		*/
		/* network (e.g., all IP hosts/routers)							*/
		oms_data_def_entry_insert (category_name, i_th_ping_pattern_info_ptr->name, i_th_ping_pattern_info_ptr); 
		}

	FOUT;
	}

static void
attr_def_global_rte_table_export (const char* category_name)
	{
	Objid					rte_table_compound_objid;
	Objid					rte_table_objid;
	Objid					rte_exp_times_comp_objid;
	Objid					rte_exp_time_objid;
	int						i_th_time;
	Boolean					status;
	int						exp_time_count;
	List*					exp_time_lptr;
	double*					exp_time_item;
	
	
	FIN (attr_def_global_rte_table_export (const char* category_name));
	
	op_ima_obj_attr_get (my_objid, "IP Route Table Export", &rte_table_compound_objid);
	
	rte_table_objid = op_topo_child (rte_table_compound_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (rte_table_objid, "Status", &status);
	
	/* Only read the remaining attributes if the Global Export has been enabled */
	if (status == OPC_TRUE)
		{
		/* Create the list that will hold the export times */
		exp_time_lptr = op_prg_list_create ();
		
		/* Read the export times from the compound object */
		op_ima_obj_attr_get (rte_table_objid, "Export Time(s) Specification", &rte_exp_times_comp_objid);
		
		exp_time_count = op_topo_child_count (rte_exp_times_comp_objid, OPC_OBJTYPE_GENERIC);
		
		for (i_th_time = 0; i_th_time < exp_time_count; i_th_time++)
			{
			rte_exp_time_objid = op_topo_child (rte_exp_times_comp_objid, OPC_OBJTYPE_GENERIC, i_th_time);
			
			exp_time_item = (double *) op_prg_mem_alloc (sizeof (double));
			
			op_ima_obj_attr_get (rte_exp_time_objid, "Time", exp_time_item);
			
			/* Special case for export at the End of Simulation */
			if (*exp_time_item == -1.0)
				*exp_time_item = OPC_DBL_INFINITY;
			
			op_prg_list_insert_sorted (exp_time_lptr, exp_time_item, attr_def_exp_time_comp);
			}
		
		
		/* Register the IP Global Route Export array with the network-wide attribute database	*/
		oms_data_def_entry_insert (category_name, "IP Global Route Export", exp_time_lptr);
		}

	FOUT;
	}

static int
attr_def_exp_time_comp (const void* value1, const void* value2)
	{
	double i,j;
	
	FIN (attr_def_exp_time_comp (const void* value1, const void* value2));
	
	i = *(double *)value1;
	j = *(double *)value2;
	
	if (i < j) 
		{
		FRET (1);
		}
	else if (i > j)
		{
		FRET (-1);
		}
	else
		{
		FRET (0);
		}
	}
   
			

static void
attr_def_rp_info_parse (const char* category_name)
	{
	Objid					rp_info_compound_objid;
	Objid					rp_info_objid;
	List*					rp_info_list_ptr;
	IpT_Pim_Sm_Rp_Info*		rp_info_ptr;
	int						num_rp_info, i;
	char					group_address [IPC_ADDR_STR_LEN];
	char					rp_address [IPC_ADDR_STR_LEN];
	

	/** Obtains the Rendezvous Point (RP) Information for IP group	**/
	/** addresses from the compound attribute "RP Information".		**/
	/** Stores this information in a list and register the list in  **/
	/** the network-wide attribute database							**/
	FIN (attr_def_rp_info_parse (category_name));

	/* Create a list to store the RP information	*/
	rp_info_list_ptr = op_prg_list_create ();

	/* Obtain the handle for "RP Information" compound attribute	*/
	op_ima_obj_attr_get (my_objid, "Rendezvous Point Information", &rp_info_compound_objid);

	/* Determine the number of rows	*/
	num_rp_info = op_topo_child_count (rp_info_compound_objid, OPC_OBJTYPE_GENERIC);

	/* Parse each row and get the RP information	*/
	for (i=0; i<num_rp_info; i++)
		{
		/* Get the handle to ith row	*/
		rp_info_objid = op_topo_child (rp_info_compound_objid, OPC_OBJTYPE_GENERIC, i);

		/* Create a RP information data structure	*/
		rp_info_ptr = ip_pim_sm_rp_info_alloc ();

		/* Read the "IP Group Address" information */
		op_ima_obj_attr_get (rp_info_objid, "IP Group Address", group_address);

		/* Read the "RP Address" information	*/
		op_ima_obj_attr_get (rp_info_objid, "Rendezvous Point Address", rp_address);

		/* Store this RP information in the data structure	*/
		rp_info_ptr->grp_addr 			= ip_address_create (group_address);
		rp_info_ptr->rp_addr 			= ip_address_create (rp_address);
		rp_info_ptr->mask				= 32;
		rp_info_ptr->rp_source_proto	= IpC_RP_Info_Source_Conf_Object;
		rp_info_ptr->overwrite			= OPC_FALSE;

		/* Insert the data structure in the RP information list	*/
		op_prg_list_insert (rp_info_list_ptr, rp_info_ptr, OPC_LISTPOS_TAIL);
		}

	/* Register the RP information list with the network-wide attribute database	*/
	oms_data_def_entry_insert (category_name, "RP Information Table", rp_info_list_ptr);

	FOUT;
	}


static void
ip_attr_warn (const char *msg)
	{
	/** Print a warning message and resume. **/
	FIN (ip_attr_warn (msg));

	op_sim_message ("Warning from IP common attribute object (ip_attribute_definer):", msg);

	FOUT;
	}

static void
ip_attr_error (const char *msg)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ip_rte_error (msg));

	op_sim_end (
		"Error in IP common attribute object (ip_attribute_definer):",
		msg,
		"Terminating the simulation.", OPC_NIL); 
	FOUT;
	}

static void
ip_attr_notification_log_init (void)
    {
    int				ip_attr_conf_log_limit    = 64;
    static Boolean	ip_attr_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by other functions to log messages.		**/
    FIN (ip_attr_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (ip_attr_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		ip_attr_notif_log_initialized = OPC_TRUE;

		/* If present, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (IPC_CONF_LOG_LIMIT))
			op_ima_sim_attr_get (OPC_IMA_INTEGER, IPC_CONF_LOG_LIMIT, &ip_attr_conf_log_limit);

		/* Configuration related notification handles.			*/
		ip_attr_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"IP", "Setup", ip_attr_conf_log_limit);
		}

    FOUT;
    }


static void
ip_attr_distribution_arguments_error_log_write (const char pdf_name [64], 
	double pdf_arg, const char attribute1 [128], const char attribute2 [128])
    {
    /** This message is generated when a PDF requiring two 		**/
	/** arguments was selected with only argument specified.	**/
    FIN (ip_attr_distribution_argument_error_log_write (pdf_name, pdf_arg, attribute1, attribute2));
 
    op_prg_log_entry_write (ip_attr_conf_log_handle,
        "ERROR(S):\n"
		" The distribution <%s> has been 		\n"
		" supplied with only one argument 		\n"
		" or the second argument was lesser than\n"
		" or equal to zero.						\n"
        "\n"
        "ACTION(S):\n"
		" Setting the distribution function for	\n"
		" the attribute: %s\n"
		" to \"exponential\" with a mean of: %g	\n"
        "\n"
        "SUGGESTIONS:\n"
		" Specify two arguments for the attribute\n"
		" <%s>.\n"
		" These arguments should be separated by\n"
		" a space and the second argument should\n"
		" be greater than zero.					\n",
		pdf_name, attribute1, pdf_arg, attribute2);
 
    FOUT;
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
	void ip_attribute_definer (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ip_attribute_definer_init (int * init_block_ptr);
	void _op_ip_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ip_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ip_attribute_definer_alloc (VosT_Obtype, int);
	void _op_ip_attribute_definer_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ip_attribute_definer (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ip_attribute_definer ());

		{
		/* Temporary Variables */
		Prohandle				own_prohandle;
		Objid					own_node_objid;
		char					proc_model_name [64];
		OmsT_Pr_Handle			own_process_record_handle;
		
		
		
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("ip_attribute_definer")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (parse) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "parse", "ip_attribute_definer [parse enter execs]")
				FSM_PROFILE_SECTION_IN ("ip_attribute_definer [parse enter execs]", state0_enter_exec)
				{
				/* Obtain commonly used identification information and store them into the 			*/
				/* corresponding state variables.													*/ 
				my_objid       = op_id_self ();
				own_node_objid = op_topo_parent (my_objid);
				own_prohandle  = op_pro_self ();
				op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
				
				/* Register the process model into process registery. The existence of this node	*/
				/* will be checked by IP modules using oms_process_discover and protocol attribute.	*/
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid, my_objid, 
				                                                                      own_prohandle, proc_model_name);
				oms_pr_attr_set (own_process_record_handle,
								"protocol",		OMSC_PR_STRING,		"ip_attribute_object",
								OPC_NIL);
				
				/* Initialize the simulation log handles.											*/
				ip_attr_notification_log_init ();
				
				/* Parse the compound attribute IP Compression Info, fill the data structures and	*/
				/* register them into network-wide attribute database.								*/
				attr_def_ip_compress_info_parse ("IP Compression Information");
				
				/* Determine attribute values for the IP ping feature. Each node has the capability	*/
				/* of sending ICMP echo request/reponse messages, if they enabled this feature.		*/
				attr_def_ip_ping_info_parse ("IP Ping Parameters");
				 
				/* Get the Rendezvous Point (RP) Information for the IP group addresses from	*/
				/* the compound attribute "RP Information", store it in a list and register the	*/
				/* list in the network-wide attribute database.									*/
				attr_def_rp_info_parse ("IP Multicast Information");
				
				/* Get the list of times to export the IP Common Route Tables of every router */
				/* in the simulation. */
				attr_def_global_rte_table_export ("IP Global Route Export Table");
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ip_attribute_definer")


			/** state (parse) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "parse", "ip_attribute_definer [parse exit execs]")


			/** state (parse) transition processing **/
			FSM_TRANSIT_MISSING ("parse")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ip_attribute_definer")
		}
	}




void
_op_ip_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ip_attribute_definer_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ip_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__;
#endif

	FIN_MT (_op_ip_attribute_definer_terminate ())

	if (1)
		{

		/* Termination Block */

		BINIT
		{
		
		}

		/* End of Termination Block */

		}
	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ip_attribute_definer_svar function. */
#undef my_objid
#undef ip_attr_conf_log_handle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ip_attribute_definer_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ip_attribute_definer_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ip_attribute_definer)",
		sizeof (ip_attribute_definer_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ip_attribute_definer_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ip_attribute_definer_state * ptr;
	FIN_MT (_op_ip_attribute_definer_alloc (obtype))

	ptr = (ip_attribute_definer_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ip_attribute_definer [parse enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ip_attribute_definer_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ip_attribute_definer_state		*prs_ptr;

	FIN_MT (_op_ip_attribute_definer_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ip_attribute_definer_state *)gen_ptr;

	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("ip_attr_conf_log_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_attr_conf_log_handle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

