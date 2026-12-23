/* PROVENANCE: the reference's own process model ip/ip_vpn_config.pr.m, OPNET Modeler 14.5
 * standard model library, turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m ip_vpn_config -mod_dirs C:\Users\Docker\nlgen_pr
 * (38733 bytes, 1139 lines as generated; sha256 ff1db55c05bf10f86091dd3679ca1618537c9b099b70c142a007b0a222f99861).
 * The installation ships this model as a .pr.m only. Manifest row: model `ip_vpn_config` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: ip_vpn_config.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ip_vpn_config_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA39 6B2AFA39 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <math.h>
#include <string.h>
#include <opnet.h>
#include <oms_dist_support.h>
#include <oms_data_def.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_support.h>
#include "ip_vpn_support.h" 
#include "ip_vpn_conf_log_support.h"

#define LTRACE_ACTIVE	(op_prg_odb_ltrace_active ("ip_vpn_config"))

/* The initialization of this process model relies on	*/
/* the completion of initialization of IP 				*/
#define IP_INIT_INTRPT_COUNT	  4
#define	IP_INIT_WAIT			-99
#define IP_VPN_CONFIG_START		-98

#define	INIT_WAIT				(intrpt_code == IP_INIT_WAIT)
#define	IP_INIT_COMPLETE		(intrpt_code == IP_VPN_CONFIG_START)


/* Internally Callable Procedures */
static void 	   ip_vpn_conf_sv_init ();
static void 	   ip_vpn_conf_comp_attr_parse();
static void 	   ip_vpn_conf_error (const char*, const char*, const char*);
static void 	   ip_vpn_conf_delay_info_parse (Objid, VpnT_Delay_Info*);
static void		   ip_vpn_conf_background_traffic_parse (Objid bk_objid, List* bk_lptr);
static void 	   ip_vpn_conf_client_parse (Objid, List*);
static void        ip_vpn_conf_entry_build (VpnT_Tunnel_Desc* tunnel_ptr,
						char* tunnel_src_name, char* tunnel_dest_name,
						VpnT_Delay_Info* delay_ptr, VpnT_Tunnel_Mode vpn_operation_mode,
						List* client_list, List* background_lptr);
static Compcode    ip_vpn_conf_entry_validate (VpnT_Tunnel_Desc* tunnel_ptr);
static Objid       ip_vpn_conf_hname_to_objid_obtain (const char* source_node_name);
static InetT_Address ip_vpn_conf_hname_to_ip (const char* name);
static Objid 	   ip_vpn_conf_ipobjid_obtain (Objid node_objid);
static int  	   ip_vpn_conf_steam_id_obtain (Objid temp_objid, Objid tunnel_src_objid);
static IpT_Info*   ip_vpn_conf_ip_info_obtain (Objid node_objid);
static void 	   ip_vpn_conf_max_num_tunnel_parse(void);

/* Log is in ip_vpn_conf_log_support.ex.c */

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
	Objid	                  		my_objid                                        ;	/* The object id of this module.  */
	Prohandle	              		own_prochandle                                  ;
	char	                   		proc_model_name[32]                             ;	/* Own process model name  */
	Objid	                  		own_node_objid                                  ;
	OmsT_Pr_Handle	         		own_process_record_handle                       ;
	int	                    		ip_init_intrpt_count                            ;	/* Number of wait this process has to do before it should notify IP  */
	} ip_vpn_config_state;

#define my_objid                		op_sv_ptr->my_objid
#define own_prochandle          		op_sv_ptr->own_prochandle
#define proc_model_name         		op_sv_ptr->proc_model_name
#define own_node_objid          		op_sv_ptr->own_node_objid
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define ip_init_intrpt_count    		op_sv_ptr->ip_init_intrpt_count

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ip_vpn_config_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ip_vpn_config_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void 
ip_vpn_conf_sv_init ()
	{
	/** Initialize state variable and register the process model **/
	FIN (ip_vpn_conf_sv_init ());
	my_objid       = op_id_self ();
	own_node_objid = op_topo_parent (my_objid);
	own_prochandle  = op_pro_self ();
	op_ima_obj_attr_get (my_objid, "process model", proc_model_name);

	/* Register the process model into process registery.          */
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid, my_objid, 
                                                                      own_prochandle, proc_model_name);
	oms_pr_attr_set (own_process_record_handle,
				"protocol",		OMSC_PR_STRING,		"ip_vpn_config_object",
				OPC_NIL);

	/* Initialize the list that will contain VPN		*/
	/* information. Once the list has been created, set	*/
	/* a flag indicating that this should be created	*/
	/* once again. Note that many VPN configuration		*/
	/* objects may be present in the network			*/
	if ( ip_vpn_list_ptr == OPC_NIL )
		{
		/* The ip_vpn_list_ptr is defined in oms_ip_vpn_support.h */
		ip_vpn_list_ptr = op_prg_list_create ();
		}
	
	FOUT;
	}

static void
ip_vpn_conf_comp_attr_parse ()
	{
	VpnT_Tunnel_Desc* 	tunnel_ptr;
	int     			num_tunnel_conf;
	int     			i;
	Objid   			vpn_def_objid;
	Objid				vpn_child_objid;
	Objid      			delay_def_objid;
	Objid				client_def_objid;
	Boolean 			operation_mode;
	VpnT_Tunnel_Mode	vpn_operation_mode;
	char    			tunnel_src_name [512];
	char				tunnel_dest_name [512];
	List*				client_lptr;
	char				str0 [512];
	VpnT_Delay_Info* 	delay_ptr = OPC_NIL;
	
	/** Parse the VPN information and keep them in network	**/
	/** wide ip_vpn_list_ptr which is defined in the header	**/
	/** file ip_vpn_support.h.								**/
	FIN (ip_vpn_conf_comp_attr_parse ());
	
	/* Obtain the VPN configuration compound attribute object id */
	op_ima_obj_attr_get (my_objid, "VPN Configuration", &vpn_def_objid);
	
	/* Get the number of VPN specificaiton */
	num_tunnel_conf = op_topo_child_count (vpn_def_objid, OPC_OBJTYPE_GENERIC);
	
	/* Parse compound attribute table and store element in VPN */
	/* list                                                    */
	for (i = 0; i < num_tunnel_conf; i++)
		{
		/* Get the child object ID that represents on VPN */
		vpn_child_objid = op_topo_child (vpn_def_objid, OPC_OBJTYPE_GENERIC, i);

		/* verify vpn_child is valid */
		if (vpn_child_objid == OPC_OBJID_INVALID)
			{
			ip_vpn_conf_error ("Invalid VPN Configuration Attribute Object ID",
				"Ensure that the name of the attribute is: VPN Configuration", OPC_NIL);
			}
		
		/* Obtain source and destination node names */
		op_ima_obj_attr_get (vpn_child_objid, "Tunnel Source Name", tunnel_src_name);
		op_ima_obj_attr_get (vpn_child_objid, "Tunnel Destination Name", tunnel_dest_name);

		/* Print some debugging information */
		if (LTRACE_ACTIVE)
			{
			sprintf (str0, "Reading Source (%s) Destination (%s) pair", tunnel_src_name, tunnel_dest_name);
			op_prg_odb_print_major (str0, OPC_NIL);
			}
		
		/* Obtain delay info object id                */
		op_ima_obj_attr_get (vpn_child_objid, "Delay Information", &delay_def_objid);
		

		/* Create a delay infomation pointer          */
		delay_ptr = (VpnT_Delay_Info *) op_prg_mem_alloc (sizeof (struct VpnT_Delay_Info));
		if (delay_ptr == OPC_NIL)
			{
			 ip_vpn_conf_error("Unable to allocation memory to store delay info",
				 OPC_NIL,OPC_NIL);
			 }
		
		/* Parse delay information                    */		
		ip_vpn_conf_delay_info_parse (delay_def_objid, delay_ptr);
		
		/* Obtain operation mode default is Voluntary */
		vpn_operation_mode = VpnC_Tunnel_Mode_Voluntary;
		op_ima_obj_attr_get(vpn_child_objid,"Operation Mode",&operation_mode);
		if(operation_mode == OPC_TRUE)
			vpn_operation_mode = VpnC_Tunnel_Mode_Compulsory;
			
		/* Obtain client list */
		if( (client_lptr = op_prg_list_create ()) == OPC_NIL)
			{	
			ip_vpn_conf_error("Unable to allocation memory to store client name list",
				OPC_NIL,OPC_NIL);
			}
		op_ima_obj_attr_get(vpn_child_objid, "Remote Client List", &client_def_objid);
		ip_vpn_conf_client_parse (client_def_objid, client_lptr);
		
		
		/* Create a tunnel entry data structure */
		if( (tunnel_ptr = (VpnT_Tunnel_Desc *) op_prg_mem_alloc (sizeof (struct VpnT_Tunnel_Desc))) == OPC_NIL)
			{
			ip_vpn_conf_error ("Unable to allocation memory to store tunnel info",
				 OPC_NIL,OPC_NIL);
			}
		
		/* Build a tunnel data entry */	
		ip_vpn_conf_entry_build (tunnel_ptr, tunnel_src_name, tunnel_dest_name,
			delay_ptr, vpn_operation_mode, client_lptr, OPC_NIL);

		/* Validate tunnel entry */
		if( ip_vpn_conf_entry_validate (tunnel_ptr) == OPC_COMPCODE_SUCCESS )
			{
			/* Insert tunnel entry into global VPN list */
			op_prg_list_insert (ip_vpn_list_ptr, tunnel_ptr, OPC_LISTPOS_TAIL);
			
			}
		else
			{
			/* release all the allocated memory */
			op_prg_mem_free(delay_ptr);
			op_prg_mem_free(tunnel_ptr);
			}
		
		}/* for */
   
	FOUT;
	}

static void
ip_vpn_conf_ip_notfiy ()
	{
	Objid 				host_objid;
	Objid				ip_objid;
	int					i, list_size;
	VpnT_Tunnel_Desc*	tunnel_ptr;
	Ici*				iciptr;
	
	/** Notify VPN tunnel source and destination node to  **/
	/** build VPN tunnel table.							  **/
	/** The interface between this process model and the  **/
	/** ip_rte_v4 process models is described here.       **/
	/** For each tunnel description row, the source and   **/
	/** destination node "ip" module will get a remote    **/
	/** interrupt with a Ici of type IpC_Rte_Vpn_Ici.     **/
	/** The Ici is associated with   	  				  **/
	/** the remote interrupt. The Ici format is "vpn_init_**/
	/** req". The ici contains a pointer to the tunnel    **/
	/** descriptor in the field "tunnel descriptor".      **/
	/** Upon receiving the remote interrupt by ip_rte_v4  **/
	/** the ip module will invoke the child process ip_vpn**/
	/** to handle the remote interrupt. The ip module dis-**/
	/** tinguishes remote interrupt from rsvp or igmp by  **/
	/** the ici type. Potentially, the ip module  		  **/
	/** could get more than one initialize remote inter-  **/
	/** rupt. IP module will create the child process at  **/
	/** the first remote interrupt.After the first one,   **/
	/** ip simply invoke the existing child process.      **/
	/** the child process creates a table to store the    **/
	/** tunnel descriptor the first time it initilizes.   **/
	/** after the first time, it simply adds more entries **/
	/** in the table.                                     **/

	FIN (ip_vpn_conf_ip_notfiy ());
		
	/* Get the size of global VPN configuration list */
	list_size = op_prg_list_size (ip_vpn_list_ptr);
	if (list_size > 0)
		{
		/* Notify all the source and destination nodes */
		for (i = 0; i < list_size; i++)
			{
			/* Obtain a handle to the tunnel description */
			tunnel_ptr = (VpnT_Tunnel_Desc *) op_prg_list_access (ip_vpn_list_ptr, i);
			
			/* Notify the source of this tunnel to build tunnel */
			/* Create an Ici associate with the interrupt, pass */
			/* tunnel descriptor pointer to the ip module using */
			/* ici.                                             */
			host_objid = tunnel_ptr->src_objid;
			ip_objid   = ip_vpn_conf_ipobjid_obtain (host_objid);
			iciptr = op_ici_create ("vpn_init_req");
			op_ici_attr_set (iciptr, "tunnel descriptor", tunnel_ptr);
			op_ici_attr_set (iciptr, "type", IpC_Rte_Vpn_Ici);
			op_ici_install (iciptr);
			op_intrpt_schedule_remote ( op_sim_time (), VpnC_Init_Code, ip_objid);

			/* Notify the destination of this tunnel to build tunnel*/			
			/* Create an Ici associate with the interrupt, pass 	*/
			/* tunnel descriptor pointer to the ip module using 	*/
			/* ici.                                             	*/
			host_objid =  tunnel_ptr->dest_objid;
			ip_objid   = ip_vpn_conf_ipobjid_obtain (host_objid);
			iciptr = op_ici_create ("vpn_init_req");
			op_ici_attr_set (iciptr, "tunnel descriptor", tunnel_ptr);
			op_ici_attr_set (iciptr, "type", IpC_Rte_Vpn_Ici);
			op_ici_install (iciptr);
			op_intrpt_schedule_remote ( op_sim_time (), VpnC_Init_Code, ip_objid);
			
			/* Deinstall the ici pointer to prevent further association.*/
			op_ici_install(OPC_NIL);
			
			}/* for */
		}
	
	FOUT;
	}

static Objid
ip_vpn_conf_ipobjid_obtain (Objid node_objid)
	{
	OmsT_Pr_Handle 			process_record_handle;
	List* 					process_handle_lptr;
	Objid 					ip_objid = OPC_OBJID_INVALID;
	
	/** This function get the module object id of "ip" **/
	/** in a given node 							   **/
	FIN (ip_vpn_conf_ipobjid_obtain (node_objid));
	
	/* Get a list to hold the ip process handle */
	process_handle_lptr = op_prg_list_create ();
	
	/* Get the ip module process handle list pointer */
	oms_pr_process_discover (OPC_OBJID_INVALID, process_handle_lptr,
		"node objid",	OMSC_PR_OBJID,		node_objid,
		"protocol",		OMSC_PR_STRING,		"ip",
		OPC_NIL);
	
	/* Access the list */
	if (op_prg_list_size (process_handle_lptr) == 1)
		{
		/* Obtain the discovered process record handle */
		process_record_handle = (OmsT_Pr_Handle)
		op_prg_list_access(process_handle_lptr, OPC_LISTPOS_HEAD);
	
		/* Get the ip module object id */
		oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &ip_objid);
		}
	else
		{
		op_sim_end ("Process discovery from process registry failed:",
				   "\t No or more than one process(es) exist with their",
				   "\t protocols as \"ip\". Check process",
				   "\t registration for other processes in this node.");
		}
	
	/* Deallocate no longer needed process registry information.	*/
	while (op_prg_list_size (process_handle_lptr))
		{
		op_prg_list_remove (process_handle_lptr, OPC_LISTPOS_HEAD);
		}
	op_prg_mem_free (process_handle_lptr);

	FRET (ip_objid);
	}
	
static void
ip_vpn_conf_delay_info_parse (Objid delay_def_id, VpnT_Delay_Info* delay_ptr)
	{
	Objid			 child_objid;
	char			 encrypt_str [256];
	char			 decrypt_str [256];

	/** This function parse the delay information from VPN configuration object **/
	FIN(ip_vpn_conf_delay_info_parse (delay_def_id, delay_ptr));

	/* Obtain teh specified delay distributions.	*/
	child_objid = op_topo_child (delay_def_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_objid, "Encryption Delay", encrypt_str);
	op_ima_obj_attr_get (child_objid, "Decryption Delay", decrypt_str);
	
	/* Create distribution handles and store them	*/
	/* for later re-use.							*/
	delay_ptr->encryption_delay = oms_dist_load_from_string (encrypt_str);
	delay_ptr->decryption_delay = oms_dist_load_from_string (decrypt_str);
	
	FOUT;
	}

static void
ip_vpn_conf_background_traffic_parse (Objid bk_objid, List* bk_lptr)
	{
	Objid 					child_objid;
	int    					i, num_child;
	VpnT_Background_Info* 	background_info_ptr;
	double					start;
	double					end;
	double					traffic;
	
	/* This function get the background traffic informaiton*/
	FIN (ip_vpn_conf_background_traffic_parse(bk_objid, bk_lptr));

	/* Number of background traffic configuration */
	num_child = op_topo_child_count (bk_objid, OPC_OBJTYPE_GENERIC);
	
	for ( i = 0; i < num_child; i++)
		{
		child_objid = op_topo_child (bk_objid, OPC_OBJTYPE_GENERIC, i);
		op_ima_obj_attr_get (child_objid, "Start Time", &start);
		op_ima_obj_attr_get (child_objid, "End Time",   &end);
		op_ima_obj_attr_get (child_objid, "Traffic",    &traffic);
		/* if 0 is in the box, that means there is no background traffic*/
		if (traffic<1.e-9)
			{
			/* No background traffic is specified */
			continue;
			}
		else
			{
			/* Create data structure to store the informaiton */
			background_info_ptr = (VpnT_Background_Info *) op_prg_mem_alloc (sizeof (struct VpnT_Background_Info));
			if (background_info_ptr == OPC_NIL)
				{
				ip_vpn_conf_error ("Unable to allocation memory to store background info",
					OPC_NIL,OPC_NIL);
				}
			background_info_ptr->start   = start;
			background_info_ptr->end     = end;
			background_info_ptr->traffic = traffic;
			
			/* Store the information into a list */
			op_prg_list_insert (bk_lptr, background_info_ptr, OPC_LISTPOS_TAIL);
			}
		}/* for */
	
	FOUT;
	}

static void
ip_vpn_conf_client_parse (Objid client_def_objid, List* client_lptr)
	{
	int				i, num_child;
	char			client_name [1024];
	Objid			child_objid;
	char*			temp_ptr;
	
	/** Parse the client names. Client names are stored in **/
	/** a list. The list is used for building a tunnel     **/
	/** description entry.                                 **/
	FIN (ip_vpn_conf_client_parse(client_def_objid, cliet_lptr));
	num_child = op_topo_child_count (client_def_objid, OPC_OBJTYPE_GENERIC);
	
	for ( i = 0; i < num_child; i++)
		{
		child_objid = op_topo_child (client_def_objid, OPC_OBJTYPE_GENERIC, i);
		op_ima_obj_attr_get (child_objid, "Client Node Name", client_name);
		if( strcmp (client_name, "None") )
			{
			/* The client name is valid.Insert it into the list */
			/* allocate memory to store the names of the client */
			temp_ptr = (char *) op_prg_mem_alloc ( sizeof (char) *(strlen (client_name)+1) );
			strcpy ( temp_ptr, client_name );
			op_prg_list_insert (client_lptr, temp_ptr, OPC_LISTPOS_TAIL);
			}
		}
	FOUT;
	}

static void 
ip_vpn_conf_entry_build (VpnT_Tunnel_Desc* tunnel_ptr, char* tunnel_src_name, char* tunnel_dest_name,
			VpnT_Delay_Info* delay_ptr, VpnT_Tunnel_Mode vpn_operation_mode, List* client_lptr, List* background_lptr)
	{
	int* 			client_strm_id;
	int		 		tmp_strm_id;
	int 			i, list_size;
	char 			str0 [256];
	char			str1 [IPC_ADDR_STR_LEN];
	char* 			temp_str;
	Objid 			tmp_objid;
	
	/** The function build a list entry for a tunnel description **/
	FIN (ip_vpn_conf_entry_build(tunnel_ptr, tunnel_src_name, tunnel_dest_name,
		delay_ptr, vpn_operation_mode, client_list, background_lptr));
	
	/* Filling tunnel description fields */
	tunnel_ptr->delay      = delay_ptr;
	tunnel_ptr->mode       = vpn_operation_mode;
	tunnel_ptr->background = background_lptr;
	
	/* Get the source and destination IP addresses */
	if (strcmp(tunnel_src_name, "Unspecified") == 0 ||
        strcmp(tunnel_dest_name,"Unspecified") == 0)
		{
		tunnel_ptr->src_ip  = inet_address_copy (INETC_ADDRESS_INVALID);
		tunnel_ptr->dest_ip = inet_address_copy (INETC_ADDRESS_INVALID);
		FOUT;
		}
	else
		{
		tunnel_ptr->src_ip      = ip_vpn_conf_hname_to_ip (tunnel_src_name);
		tunnel_ptr->dest_ip     = ip_vpn_conf_hname_to_ip (tunnel_dest_name);	
		tunnel_ptr->src_objid   = ip_vpn_conf_hname_to_objid_obtain (tunnel_src_name);
		tunnel_ptr->dest_objid  = ip_vpn_conf_hname_to_objid_obtain (tunnel_dest_name);
		strcpy (tunnel_ptr->src_name,  tunnel_src_name);
		strcpy (tunnel_ptr->dest_name, tunnel_dest_name);
		}
	
	/* Print some debugging information */
	if (LTRACE_ACTIVE)
		{
		inet_address_print(str1,tunnel_ptr->src_ip);
		sprintf (str0, "Source      Node Name (%s) IP Address (%s)", tunnel_src_name, str1);
		op_prg_odb_print_major (str0, OPC_NIL);
		inet_address_print(str1,tunnel_ptr->dest_ip);
		sprintf (str0, "Destination Node Name (%s) IP Address (%s)",tunnel_dest_name, str1);
		op_prg_odb_print_major (str0, OPC_NIL);
		}

	/* Get  instream of all client  */
	tunnel_ptr->client_lptr = op_prg_list_create ();

	/* Get instream connectting client node and source node*/
	list_size = op_prg_list_size (client_lptr);
	for(i = 0; i < list_size; i++)
		{
		/* Get name of each client in turn */
		temp_str = (char*) op_prg_list_access (client_lptr, i);
		
		/* Get the objid of the client node */
		tmp_objid   = ip_vpn_conf_hname_to_objid_obtain (temp_str);
	    /* Get the stream id of the link between client and tunnel source */
		tmp_strm_id = ip_vpn_conf_steam_id_obtain (tmp_objid, tunnel_ptr->src_objid);
		if (tmp_strm_id != OPC_STRM_INVALID)
			{
			/* Insert the client ip address into the tunnel client list */
			client_strm_id  = (int*) op_prg_mem_alloc (sizeof (int));
			*client_strm_id = tmp_strm_id;
			op_prg_list_insert (tunnel_ptr->client_lptr, client_strm_id, OPC_LISTPOS_TAIL);
    
			/* Print some debugging information */
			if (LTRACE_ACTIVE)
				{
				sprintf (str0, "Client Name (%s) stream id (%d)",temp_str, *client_strm_id);
				op_prg_odb_print_major (str0, OPC_NIL);
				}
			}
		else
			{
			/* The stream id  is invalide. Just ignore it */
			/* without creating a entry in the client list*/
			/* All the error messages should be handled in*/
			/* tunnel validating function.                */
			ip_vpn_conf_client_instream_invalid_log_write (tunnel_src_name, temp_str, tmp_strm_id);
			continue;
			}
		}/* for */
	
	/* Free the memory for holding client names */
	op_prg_list_free (client_lptr);
	op_prg_mem_free (client_lptr);
	FOUT;
	}

static Compcode
ip_vpn_conf_entry_validate(VpnT_Tunnel_Desc* tunnel_ptr)
	{
	Boolean				src_dest_ip_valid   = OPC_FALSE;
	int 				list_size;
	
	/** Validate a tunnel entry before insert it into **/
	/** tunnel list.                                  **/
	FIN (ip_vpn_conf_entry_validate(tunnel_ptr));
	
	/* Validate source  and destination ip addresses */
	src_dest_ip_valid = (inet_address_valid (tunnel_ptr->src_ip)) &&
						(inet_address_valid (tunnel_ptr->dest_ip)) &&
						(! inet_address_equal (tunnel_ptr->src_ip ,tunnel_ptr->dest_ip));
	if (!src_dest_ip_valid)
		{
		/* Source and destination IP address invalid    */
		/* write log message about tunnel configuration */
		ip_vpn_conf_src_dest_ip_invalid_log_write (tunnel_ptr->src_name, tunnel_ptr->src_ip, tunnel_ptr->dest_name, tunnel_ptr->dest_ip);
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* Check client instream list */
	list_size = op_prg_list_size (tunnel_ptr->client_lptr);
	if (list_size == 0)
		{
		/* No client exits */
		ip_vpn_conf_no_client_log_write ();
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}

static InetT_Address
ip_vpn_conf_hname_to_ip(const char* name)
	{
	Objid 					node_objid;
	IpT_Info*				ip_info_ptr;
	IpT_Interface_Info* 	ip_intf_info_ptr;
	InetT_Address			ret_value;
	
	/* This function find the IP address of a given node by name      */
	/* the INETC_ADDRESS_INVALID is returned if the node contains          */
	/* no IP module, or the name of the node is not unique throughout */
	/* the network model. On a router where multiple IP interfaces    */
	/* exist the first IP address on the interface list is returned   */
	FIN (ip_vpn_conf_hname_to_ip(name));

	node_objid = ip_vpn_conf_hname_to_objid_obtain (name);
	if (node_objid == OPC_OBJID_INVALID)
		{
		FRET (inet_address_copy (INETC_ADDRESS_INVALID));
		}
	else
		{
		ip_info_ptr = ip_vpn_conf_ip_info_obtain (node_objid);
		if (ip_info_ptr == OPC_NIL)
			{
			/* Node is not connected to anything         */
			
			ip_vpn_conf_not_connected_log_write (node_objid, name);
			FRET (inet_address_copy (INETC_ADDRESS_INVALID));
			}
		else
			{
			/* Get the first entry in the interface table */
			ip_intf_info_ptr = (IpT_Interface_Info *) op_prg_list_access (ip_info_ptr->ip_iface_table_ptr, 0);
			ret_value = inet_address_from_ipv4_address_create (ip_intf_info_ptr->addr_range_ptr->address);

			FRET (ret_value);
			}
		}
	}

static IpT_Info*
ip_vpn_conf_ip_info_obtain (Objid node_objid)
	{
	OmsT_Pr_Handle 			process_record_handle;
	List* 					process_handle_lptr;
	IpT_Info*				ip_info_ptr;
	int 					list_size;
	
	/* This function find the IP info pointer of a node  by node id   */
	/* the OPC_NIL is returned if the node contains no IP module,     */
	FIN (ip_vpn_conf_ip_info_obtain(node_objid));

	if (node_objid == OPC_OBJID_INVALID)
		{
		FRET (OPC_NIL);
		}
	else
		{
		process_handle_lptr = op_prg_list_create ();
		
		/* Discover all processes registered as ip */
		oms_pr_process_discover (OPC_OBJID_INVALID, process_handle_lptr,
			"node objid", 	OMSC_PR_OBJID, 	node_objid,
			"protocol", 	OMSC_PR_STRING, "ip",
			OPC_NIL);
		list_size = op_prg_list_size (process_handle_lptr);
		if (list_size !=1)
			{
			/* No ip module exists or more than one ip module on this node */
			op_prg_mem_free (process_handle_lptr);
			FRET(OPC_NIL);
			}
		else
			{
			/* obtain the ip process module handle */
			process_record_handle = (OmsT_Pr_Handle) op_prg_list_access(process_handle_lptr,OPC_LISTPOS_HEAD);
			oms_pr_attr_get (process_record_handle, "interface information", OMSC_PR_POINTER, &ip_info_ptr);
			/* If the node is not connected to anything, the */
			/* interface info would be empty. Issue a log    */
			/* message and return IP_ADDR_INVALID and cleanup*/
			op_prg_mem_free (process_handle_lptr);
		   	FRET(ip_info_ptr);
			}
		}
	}

static void 
ip_vpn_conf_error (const char* msg1, const char* msg2, const char* msg3)
	{	
	/** This function terminates the simulation	**/
	/** with an error message.					**/
	FIN (ip_vpn_conf_error ());

	/* Terminate the simulation with an error */
	op_sim_end ("ERROR (ip_vpn_conf.pr.m)", msg1, msg2, msg3);

	FOUT;
	}

static Objid
ip_vpn_conf_hname_to_objid_obtain (const char* object_name_value)
	{
    Objid       target_objid = OPC_OBJID_INVALID;
    /** Uses the topology analysis OMS package to determine the target  **/
    /** object identifer.                                               **/
	FIN (ip_vpn_conf_verify_node (object_name_value));

    /* Obtain the name of the object to be acted upon. It could be      */
    /* specified either as a heirarchical name or just as a valid       */
    /* object name in the subnet surrounding the "callee" node. The     */
    /* plain name takes precedence over the heirarchical name.          */

    /* Determine if a heirarchical name has been specified.             */
    if (oms_tan_name_is_heirachical (object_name_value) == OPC_TRUE)
        {
        /* The target object name is heirarchical. Obtain the object    */
        /* identifier of the targetted object.                          */
        target_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, object_name_value);
        }
    else
        {
        /* The name is not heirarchical. This mean that the object of   */
        /* interest must reside in the surrounding subnet. Obtain the   */
        /* object identifier for this object.                           */
        target_objid = op_id_from_name (op_topo_parent (own_node_objid), OPC_OBJTYPE_NDFIX, object_name_value);
        }

    FRET (target_objid);
	}

static int 
ip_vpn_conf_steam_id_obtain (Objid client_objid, Objid tunnel_src_objid)
	{
	IpT_Info* 				ip_info_ptr;
	IpT_Interface_Info* 	ip_intf_info_ptr;
	int						list_size,i;
	Objid					link_objid;
	int						num_links;
	
	/** This function find the ip stream id connected **/
	/** node client_objid and node tunnel_src_objid.  **/
	
	FIN(ip_vpn_conf_steam_id_obtain(client_objid,Objid tunnel_src_objid));
	
	/* Obtain the number of links between the two node */
	/* Note: currently only duplex links are supported */
	/* xDSL links need special attention.              */
	if(client_objid == OPC_OBJID_INVALID || tunnel_src_objid == OPC_OBJID_INVALID)
		FRET(OPC_STRM_INVALID);
	
	num_links = op_topo_connect_count (client_objid, tunnel_src_objid, OPC_OBJMTYPE_LINK);
	if(num_links !=1)
		{
		/* There are more than one links between the two node */
		/* issue a log message to indicate this.              */
		ip_vpn_conf_multiple_link_log_write (client_objid, tunnel_src_objid, num_links);
		FRET(OPC_STRM_INVALID);
		}
	else
		{
		/* Get the tunnel source node's ip interface table list*/
		ip_info_ptr = ip_vpn_conf_ip_info_obtain (tunnel_src_objid);
		if(ip_info_ptr == OPC_NIL)
			{
			/* There is no ip interface or more than one */
			/* interface exist on the node               */
			op_sim_end("Error: (ip_vpn_config). More than one interface exist",
				"or no ip interface exist in the node","","");
			}
		else
			{
			link_objid = op_topo_connect (client_objid, tunnel_src_objid, OPC_OBJMTYPE_LINK, 0);
			
			/* Get the interface table entries one by one */
			list_size = op_prg_list_size (ip_info_ptr->ip_iface_table_ptr);
			for(i=0;i<list_size;i++)
				{
				/* Find the ip interface that connect to this link */
				ip_intf_info_ptr = (IpT_Interface_Info*) op_prg_list_access (ip_info_ptr->ip_iface_table_ptr, i);
				if(ip_intf_info_ptr->phys_intf_info_ptr->connected_link_objid == link_objid)
					{
					/* Find the interface that connected to this link */
					FRET(ip_intf_info_ptr->phys_intf_info_ptr->in_port_num);
					}
				}
			}
		FRET(OPC_STRM_INVALID);
		}
	}

static void 
ip_vpn_conf_max_num_tunnel_parse ()
	{
	int* 		max_num_tunnel;
	
	/** This function parse the maximum nubmer of tunnel     **/
	/** supported by each router. This number is registered  **/
	/** as a 'global' attribute and used by all routers with **/
	/** VPN tunnel support.                                  **/
	FIN (ip_vpn_conf_max_num_tunnel_parse ());
	
	max_num_tunnel = (int *) op_prg_mem_alloc (sizeof (int));
	
	/* Get the attribute value */
	if (op_ima_sim_attr_exists ("VPN Maximum Supported Tunnels"))
		op_ima_sim_attr_get (OPC_IMA_INTEGER, "VPN Maximum Supported Tunnels", max_num_tunnel);
	else
		*max_num_tunnel = 32;
	
	/* Register the attribute in global database */
	oms_data_def_entry_insert ("IP VPN Definition","Maximum Number of Tunnel Support", max_num_tunnel);
	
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
	void ip_vpn_config (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ip_vpn_config_init (int * init_block_ptr);
	void _op_ip_vpn_config_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ip_vpn_config_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ip_vpn_config_alloc (VosT_Obtype, int);
	void _op_ip_vpn_config_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ip_vpn_config (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ip_vpn_config ());

		{
		/* Temporary Variables */
		int				intrpt_type = OPC_INT_INVALID;
		int				intrpt_code = OPC_INT_INVALID;
		/* End of Temporary Variables */


		FSM_ENTER ("ip_vpn_config")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "init", state0_enter_exec, "ip_vpn_config [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ip_vpn_config [init enter execs]", state0_enter_exec)
				{
				/** The VPN configuration object needs to wait **/
				/** for ip to initialize. 					   **/
				
				if (ip_init_intrpt_count < IP_INIT_INTRPT_COUNT)
					{	
					/* Schedule a self-interrupt to allow lower layers	*/
					/* to be configured.								*/
					op_intrpt_schedule_self (0.0, IP_INIT_WAIT);
					
					/* Increment the count of initialization interrupts	*/
					/* observed.										*/
					ip_init_intrpt_count++;
					}
				else
					{
					/* Schedule an interrupt to move on to performing	*/
					/* its own initialization.							*/
					op_intrpt_schedule_self (op_sim_time (), IP_VPN_CONFIG_START);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ip_vpn_config")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "ip_vpn_config [init exit execs]")
				FSM_PROFILE_SECTION_IN ("ip_vpn_config [init exit execs]", state0_exit_exec)
				{
				/*	Get interrupt parameters.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init) transition processing **/
			FSM_PROFILE_SECTION_IN ("ip_vpn_config [init trans conditions]", state0_trans_conds)
			FSM_INIT_COND (INIT_WAIT)
			FSM_TEST_COND (IP_INIT_COMPLETE)
			FSM_TEST_LOGIC ("init")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "INIT_WAIT", "", "init", "init", "tr_26", "ip_vpn_config [init -> init : INIT_WAIT / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "IP_INIT_COMPLETE", "", "init", "parse", "tr_28", "ip_vpn_config [init -> parse : IP_INIT_COMPLETE / ]")
				}
				/*---------------------------------------------------------*/



			/** state (parse) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "parse", state1_enter_exec, "ip_vpn_config [parse enter execs]")
				FSM_PROFILE_SECTION_IN ("ip_vpn_config [parse enter execs]", state1_enter_exec)
				{
				/* Now it is gaurantteed that IP has initialized them- 	*/
				/* selves											  	*/
				
				/* Initialize the state variables of this model.      	*/
				ip_vpn_conf_sv_init ();
				
				/* Initilize log support. not supported yet				*/
				ip_vpn_conf_notif_log_init ();
				
				/* Parse VPN information.	                          	*/
				ip_vpn_conf_comp_attr_parse ();
				
				/* Parse maxinum number of tunnel supported attribute   */
				ip_vpn_conf_max_num_tunnel_parse();
				
				/* Notify IP modules that act as source/destinations	*/
				/* of VPNs.                                         	*/
				ip_vpn_conf_ip_notfiy ();
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ip_vpn_config")


			/** state (parse) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "parse", "ip_vpn_config [parse exit execs]")


			/** state (parse) transition processing **/
			FSM_TRANSIT_MISSING ("parse")
				/*---------------------------------------------------------*/



			/** state (Init0) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (2, "Init0", "ip_vpn_config [Init0 enter execs]")
				FSM_PROFILE_SECTION_IN ("ip_vpn_config [Init0 enter execs]", state2_enter_exec)
				{
				/* Initialize the count */
				ip_init_intrpt_count = 0;
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (Init0) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "Init0", "ip_vpn_config [Init0 exit execs]")


			/** state (Init0) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Init0", "init", "tr_30", "ip_vpn_config [Init0 -> init : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (2,"ip_vpn_config")
		}
	}




void
_op_ip_vpn_config_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ip_vpn_config_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ip_vpn_config_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ip_vpn_config_svar function. */
#undef my_objid
#undef own_prochandle
#undef proc_model_name
#undef own_node_objid
#undef own_process_record_handle
#undef ip_init_intrpt_count

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ip_vpn_config_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ip_vpn_config_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ip_vpn_config)",
		sizeof (ip_vpn_config_state));
	*init_block_ptr = 4;

	FRET (obtype)
	}

VosT_Address
_op_ip_vpn_config_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ip_vpn_config_state * ptr;
	FIN_MT (_op_ip_vpn_config_alloc (obtype))

	ptr = (ip_vpn_config_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ip_vpn_config [Init0 enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ip_vpn_config_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ip_vpn_config_state		*prs_ptr;

	FIN_MT (_op_ip_vpn_config_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ip_vpn_config_state *)gen_ptr;

	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("own_prochandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_prochandle);
		FOUT
		}
	if (strcmp ("proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->proc_model_name);
		FOUT
		}
	if (strcmp ("own_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_node_objid);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("ip_init_intrpt_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_init_intrpt_count);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

