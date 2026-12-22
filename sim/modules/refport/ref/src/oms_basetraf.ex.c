/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_basetraf.ex.c (103770 bytes, 2908 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*     Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* oms_basetraf.ex.c */
/* OMS (Opnet Model Support) library for baseline traffic generation. */

/* Define a symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/***** Includes *****/
#include <opnet.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <oms_basetraf_ext.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_rte_support.h>
#include <ams_interfaces_v2.h>
#include <ams_basetraf_defs.h>
#include <fc_basetraf.h>

/***** Macros *****/
/* Macro definition for string handling. */
#define PKPRINT_STRING_INSERT(contents, list)                             \
	{                                                                          \
	op_prg_list_insert (list, prg_string_copy (contents), OPC_LISTPOS_TAIL);   \
	}

/* Option definitions */
#define OMSC_RETURN_PROFILES 			0
#define OMSC_DO_NOT_RETURN_PROFILES		1

#define TREAT_AS_ZERO 			OPC_TRUE
#define CARRY_VALUE_FORWARD		OPC_FALSE

/***** Type Definitions *****/
typedef struct
	{
	void*		addr_ptr;
	Objid		objid;
	} OmsT_Basetraf_Node_Addr;

typedef struct
	{
	int			num_locations;
	List*		dest_array;
	} OmsT_Basetraf_Dest_To_Src_Map;

typedef struct
	{
	char					dest_node_hname [OMSC_HNAME_MAX_LEN];
	int						tos;
	int						tracer_pks_per_interval;
	char					pkt_size_pdf_str [256];
	char					pkt_iatime_pdf_str [256];
	OmsT_Tracer_RR_Option	record_route_option;
	} OmsT_Basetraf_Bgutil_Specs;
	

/***** Globals *****/

Prg_List** 						OmsI_Basetraf_Node_Addr_List_Array = OPC_NIL;
OmsT_Basetraf_Dest_To_Src_Map	OmsI_Basetraf_Dest_To_Src_Map;
static Boolean bgutil_is_set = OPC_FALSE; 
								  /* different layers that need to allocate bgutil data */
								  /* will base their memory allocation decisions on the */
								  /* status of this flag - checking it with oms_basetraf*/
								  /*_is_bgutil(). */	
								  
/***** Internal Prototypes *****/

OMSC_EXPORT int
oms_topo_node_addr_comp (const void* node_addr_ptr1, const void* node_addr_ptr2);

static OmsT_Bgutil_Pdf
oms_basetraf_bgutil_pdf_from_name (const char* pdf_name);

static OmsT_Traffic_Demand_Info* oms_basetraf_traffic_flow_info_extract (Objid demand_objid, 
	OmsT_Protocol protocol, OpT_Int8 profile_include_option, double sim_duration);

static OmsT_Traffic_Demand_Info* oms_basetraf_traffic_pvc_info_extract (Objid demand_objid, 
	const char* traffic_direction_str, OpT_Int8 profile_include_option, double sim_duration,
	OmsT_Protocol protocol); 

static OmsT_Traffic_Demand_Info*
oms_basetraf_traffic_lsp_info_extract (Objid lsp_objid, double sim_duration, OmsT_Protocol protocol);

static Boolean oms_basetraf_traffic_on_vp_warn (Objid demand_objid, 
	OpT_Int8 profile_include_option);

/***** Procedures *****/

/***** Procedure to parse Fibre channel protocol-specific parameters ******/

Boolean
fc_basetraf_protocol_parse(void** protocol_info_ptr, Objid dest_objid, 
	Objid bgutil_specs_objid, Objid PRG_ARG_UNUSED (demand_objid))
    {
    FcT_Conversation_Info* fc_conv_info_ptr;
	void*                  dest_net_addr; 
	FcT_Port_Address*      dest_ptr	=	OPC_NIL; 
	Boolean                dest_set = OPC_FALSE;  
	int                    index    = OPC_INT_INVALID;
	int                    num_mods = OPC_INT_INVALID;
	Objid                  tpal_objid;
	char                   mod_pr_name [100];
	char                   tpal_addr   [100];
	
    /* Parse and populate the FC-specific parameters of the conversation */
    /* data from the traffic agenda. Called in oms_basetraf_agenda_build()*/
	
	/* Returns TRUE if the FC destination is set successfully */ 
    FIN(fc_basetraf_protocol_parse(protocol_info_ptr, dest_objid, bgutil_specs_objid, demand_objid));

    fc_conv_info_ptr = (FcT_Conversation_Info*) op_prg_mem_alloc (sizeof (FcT_Conversation_Info));
	
    op_ima_obj_attr_get (bgutil_specs_objid, "Type of Service", &fc_conv_info_ptr->qos_class);
	
	dest_set = (oms_basetraf_node_addr_from_objid (dest_objid, OmsC_Protocol_FC, &dest_net_addr) == OPC_COMPCODE_SUCCESS);
		
	/* We are currently setting the dest tpal addr as part of the data structure. */
	/* This addr will be passed to the fc_trans module from the oms_basetraf      */
	/* in the ptc memory. Depending upon this tpal address, a valid FC address    */
	/* will be picked for that node                                               */
	if (dest_set)
		{
		dest_ptr = (FcT_Port_Address *)dest_net_addr;
		fc_conv_info_ptr->dest_addr_ptr = dest_ptr;
		
		/* Determine the TPAL module objid for this destination node              */
		num_mods = op_topo_child_count (dest_objid, OPC_OBJMTYPE_QPS);

		for (index = 0; index < num_mods; index++)
			{
			tpal_objid = op_topo_child (dest_objid, OPC_OBJMTYPE_QPS, index);
			
			/* Check the process model attribute for this module                   */
			op_ima_obj_attr_get (tpal_objid, "process model", mod_pr_name);
			
			if (strcmp (mod_pr_name, "tpal_v3") == 0)
				break;
			}

		if (index == num_mods)
			op_sim_end ("Unable to find the TPAL module in the destination node", "", "", "");
		
		/* Get the tpal address from the tpal objid                                */
		op_ima_obj_attr_get (tpal_objid, "Address", tpal_addr);
		
		/* Set the TPAL address into the fc_conv_info_ptr data structure           */
		fc_conv_info_ptr->dest_tpal_addr = (char*) op_prg_mem_alloc (strlen (tpal_addr) + 1);
		strcpy (fc_conv_info_ptr->dest_tpal_addr, tpal_addr);
		}

	/* Return the ptr to the FC-specific        */
    /* conversation data in the form of 'void*' */
    *protocol_info_ptr = fc_conv_info_ptr;

    FRET(dest_set); 
    }

/****** End of FC specific functions ******/

OMSC_EXPORT double*
oms_basetraf_generation_index_get ()
	{
	static double	generation_index =  0.0;
	
	/* This function returns a pointer to the generation index */
	/* Generation index is used by any code that generates     */
	/* bgutil tracer packets. This function provides a way to  */
	/* sync the generation index by all such code so that each */
	/* code can assign a unique generation index to the tracer */
	FIN (oms_basetraf_generation_index_get ());
	
	FRET (&generation_index);
	
	}/* End oms_basetraf_generation_index_get () */

OMSC_EXPORT void
oms_basetraf_set_bgutil()
	{
	double current_time = 0.0; 
	
	/* This procedure sets the bgutil flag "bgutil_is_set" to TRUE.*/
	/* The bgutil flag controls the allocation of the bgutil routed*/
	/* state data structure. This procedure has an effect only at  */
	/* time zero.*/
	FIN(oms_basetraf_set_bgutil);
	
	current_time = op_sim_time(); 
	if (current_time == 0.0)
		{
		bgutil_is_set = OPC_TRUE; 
		}
	FOUT;
	}

OMSC_EXPORT Boolean
oms_basetraf_check_for_bgutil()
	{
	/* This checks the status of the bgutil flag.*/
	/* In order for bgutil data allocation to be */
	/* performed, the bgutil flag must be set.   */	
	FIN(oms_basetraf_check_for_bgutil);
	FRET(bgutil_is_set);
	}

OMSC_EXPORT Boolean
oms_basetraf_set_bgutil_for_demands()
{
static Boolean demand_bgutil_probed = OPC_FALSE; 
Boolean ret_value = OPC_FALSE; 
/* This function returns the state of the bgutil flag. */
/* It also has the side effect of setting the bgutil   */
/* flag to TRUE, if there is at least one bgutil demand*/
/* in the network - this global check is performed once*/

FIN(oms_basetraf_set_bgutil_for_demands);

if ((!demand_bgutil_probed) && ((op_topo_object_count (OPC_OBJTYPE_DEMAND_FLOW) > 0)
	|| (op_topo_object_count (OPC_OBJTYPE_DEMAND_CONN) > 0)))
	{
	oms_basetraf_set_bgutil(); 
	/* Make sure this global check for demands will not be repeated. */
	demand_bgutil_probed = OPC_TRUE; 
	}

/* Return the possibly updated status of the bgutil flag. */
ret_value = oms_basetraf_check_for_bgutil();  
FRET(ret_value); 
}

OMSC_EXPORT double
oms_basetraf_get_flow_index(void)
	{
	static double crt_index = 0; 
	crt_index++; 
	return(crt_index);
	}

OMSC_EXPORT Compcode
oms_basetraf_node_addr_reg (Objid objid, OmsT_Protocol protocol, void* addr_ptr)
	{
	OmsT_Basetraf_Node_Addr*			node_addr_ptr;

	/** This procedure allows a client to register an address for	**/
	/** a node objid, protocol pair.  The passed in address should	**/
	/** not be deallocated by the client until the end of the sim.	**/
	/** This address is a void* because it has meaning only to the	**/
	/** the particular traffic source of interest. It is likely to 	**/
	/** be a different type for each type of baseline traffic source**/
	FIN (oms_basetraf_node_addr_reg (objid, protocol, addr_ptr));

	/* If the array of node address lists per protocol is not yet	*/
	/* allocated, allocate it.										*/
	if (OmsI_Basetraf_Node_Addr_List_Array == OPC_NIL)
		{
		/* This memory is zeroed out per op_prg_mem_alloc API.	*/
		OmsI_Basetraf_Node_Addr_List_Array = 
			(List**) op_prg_mem_alloc (OmsC_Protocol_Count * sizeof (List*));
		}

	/* If the List for the specified protocol has not yet been	*/
	/* created, create it.										*/
	if (OmsI_Basetraf_Node_Addr_List_Array [protocol] == OPC_NIL)
		{
		/* Create the list for the specified protocol.*/
		OmsI_Basetraf_Node_Addr_List_Array [protocol] = op_prg_list_create ();
		}

	/* Allocate a structure to hold the node address information.	*/
	node_addr_ptr = (OmsT_Basetraf_Node_Addr*) 
		op_prg_mem_alloc (sizeof (OmsT_Basetraf_Node_Addr));

	/* Also store the object ID in the map; this is used by baseline traffic */
	/* 'tracer packets'	to uniquely identify destinations without using 	 */
	/* addresses (would be protocol dependent).								 */
	node_addr_ptr->objid = objid;
	node_addr_ptr->addr_ptr = addr_ptr;

	/* Insert the address structure into the specifed protocol's	*/
	/* address list; keep the list sorted by objid				    */
	prg_list_insert_sorted (OmsI_Basetraf_Node_Addr_List_Array [protocol], 
		node_addr_ptr, (PrgT_List_Compare_Proc)oms_topo_node_addr_comp);

	FRET (OPC_COMPCODE_SUCCESS);
	}


OMSC_EXPORT Compcode
oms_basetraf_node_addr_from_objid (Objid objid, OmsT_Protocol protocol, void** address_pptr)
    {
    OmsT_Basetraf_Node_Addr	*node_addr_ptr;
    OmsT_Basetraf_Node_Addr	dummy_node_addr;
    int				high_pos, low_pos;

    /** This procedure searches through the appropriate protocol	**/
    /** list and returns the address corresponding to the specified	**/
    /** node object id.					**/
	
	/** OmsI_Basetraf_Node_Addr_List_Array is a global list binding node objids **/
	/** to protocol-specific network addresses. 								**/
    FIN (oms_basetraf_node_addr_from_objid (node_hname, protocol, address_pptr, objid_ptr));

    /* Make a dummy node address for comparison to the node addrs	*/
    /* in the list.  The key is the object id. 			*/
    dummy_node_addr.objid = objid;

    /* Find the item in the list. los_pos and high_pos will be unequal if 	*/
	/* there are several matches. Ultimately, we will want to do use all of */
	/* the possible addresses for a node somehow, but at this time, just use*/
    /* the first one that is located. 										*/
    node_addr_ptr = (OmsT_Basetraf_Node_Addr*)
	prg_list_elem_find (OmsI_Basetraf_Node_Addr_List_Array [protocol],
	    (PrgT_List_Compare_Proc) oms_topo_node_addr_comp, 
		&dummy_node_addr, &low_pos, &high_pos);

    /* If the node is found, return the address and object id. */
    if (node_addr_ptr != OPC_NIL)
		{
		*address_pptr = node_addr_ptr->addr_ptr;
		FRET (OPC_COMPCODE_SUCCESS);
		}
    else
		{
		/* If no node is found return a different status code. */
		*address_pptr = OPC_NIL;
		FRET (OPC_COMPCODE_FAILURE);
		}
    }	


static OmsT_Traffic_Demand_Info*
oms_basetraf_traffic_flow_info_extract (Objid demand_objid, OmsT_Protocol protocol, 
	OpT_Int8 profile_include_option /* OMSC_RETURN_PROFILES or OMSC_DO_NOT_RETURN_PROFILES */, 
	double sim_duration)
	{
	OmsT_Traffic_Demand_Info*	demand_info_ptr = OPC_NIL; 
	char					  	tech_str [32];
	Boolean					  	technology_match = OPC_FALSE; 
	Boolean                     use_average_pk_size = OPC_FALSE;
	PrgT_Profile_Spec		  	bps_profile_spec; 
	PrgT_Profile_Handle 	  	bps_profile_hndl; 
	PrgT_Profile_Spec   	  	pps_profile_spec; 
	PrgT_Profile_Handle 		pps_profile_hndl; 
	double						per_demand_start_time; 
	double						average_pk_size = -1.0; 
	static Boolean				first_time = OPC_TRUE;
	static Boolean				include_traffic;

	/* This function extracts information (demand objid and bps/pps profiles) */
	/* from a traffic flow (IP, ATM or FC) and packages it in a data struct   */
	/* which is to be inserted in lists of demands going in or coming out of  */
	/* the current node. At this stage, we screen out all the demands whose   */
	/* traffic profiles are invalid as well as those demands whose protocol   */
	/* does not match the protocol of interest. If the demand_objid refers to */
	/* a demand not matching the protocol OR a demand with one or both (bps   */
	/* and pps) traffic profiles invalid, this function returns NIL;          */
	/* otherwise, it returns the information described above.    			  */
	/* In case of non-NIL return values, the profile information may not be   */
	/* included in the return struct, since it some cases it is not needed.   */
	/* Use the DO_NOT_RETURN_PROFILES option when building a list of incoming */
	/* traffic flows - we will not need the traffic profiles for generating   */
	/* destination to source traffic events.								  */
	FIN (oms_basetraf_traffic_flow_info_extract (demand_objid)); 

	if (first_time)
		{
		op_ima_sim_attr_get (OPC_IMA_TOGGLE, "Traffic from Traffic Flows", &include_traffic);
		first_time = OPC_FALSE;
		}

	if (!include_traffic)
		FRET (OPC_NIL);

	
	/* Check if this demand (of type flow) is not actually an IP security */
	/* demand. If it is IP security, it should not be parsed for traffic. */
	/* Since IP security demands are all of type flow, this check should  */
	/* take place in this function which extracts traffic from demands of */
	/* type flow. */
	if (op_ima_obj_attr_exists (demand_objid, "Policy Check Time")) 
		{
		FRET (OPC_NIL); 
		}	

	/* Check if this demand's technology matches the protocol. */
	/* e.g. if the protocol is IP, only treat IP demands.      */		
	op_ima_obj_attr_get_str (demand_objid, "technology", 32, tech_str);
	technology_match = OPC_FALSE; 
	
	if ((protocol == OmsC_Protocol_IP)&&((strcmp(tech_str, "IP") == 0) || (strcmp(tech_str, "IP Multicast") == 0)))
		technology_match = OPC_TRUE; 
	if ((protocol == OmsC_Protocol_ATM)&&(strcmp(tech_str, "ATM") == 0))
		technology_match = OPC_TRUE; 
	if ((protocol == OmsC_Protocol_FC)&&(strcmp(tech_str, "FC") == 0))
		technology_match = OPC_TRUE; 
	
	if (technology_match)
		{
		/* This demand is compatible with the protocol of interest */
		/* Check if it has valid traffic specifications - at this  */
		/* stage, we eliminate demands which do not carry traffic. */ 
		if (op_ima_obj_attr_exists (demand_objid, "Traffic (bits/second)") == OPC_TRUE)
			{
			op_ima_obj_attr_get (demand_objid, "Traffic (bits/second)", &bps_profile_spec); 
			
			bps_profile_hndl = prg_profile_load (bps_profile_spec); 

			/* Take into consideration only demands with valid bps profiles */
			if (bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
				{
                /* Obtain and use the average packet size configured in the attribute. */
				if (op_ima_obj_attr_exists (demand_objid, "Traffic Characteristics"))
					{
                    Objid  cmpd_objid = OPC_OBJID_INVALID;
                    Objid  traffic_specs_objid = OPC_OBJID_INVALID;
						
			        op_ima_obj_attr_get (demand_objid, "Traffic Characteristics", &cmpd_objid);
			        traffic_specs_objid = op_topo_child (cmpd_objid, OPC_OBJTYPE_GENERIC, 0);

					if (op_ima_obj_attr_exists (traffic_specs_objid, "Average Packet Size"))
						{ 
						op_ima_obj_attr_get_dbl (traffic_specs_objid, "Average Packet Size", 
							&average_pk_size);

						/* A negative value means the packet size should */
					    /* be autocalculated  from the pps profile.      */ 
					    if (average_pk_size > 0.0)
						    {
						    use_average_pk_size = OPC_TRUE;

						    /* Convert bytes into bits. */
						    average_pk_size = 8.0 * average_pk_size;
						    }
						}
					}
			   
			    if (use_average_pk_size == OPC_FALSE)
					{
				    /* Load and use the pps profile for packet size calculation. */   
				   	
				    op_ima_obj_attr_get (demand_objid, "Traffic (packets/second)", &pps_profile_spec);
				
				    pps_profile_hndl = prg_profile_load (pps_profile_spec);

					/* Sanity check */
			        if (pps_profile_hndl == PRGC_NIL_PROFILE_HANDLE)
					   {
					   use_average_pk_size = OPC_TRUE;

					   /* Use the default packet size of 237 bytes */
					   average_pk_size = 8.0 * 237.0;
					   }
				    }

				/* Take into consideration only demands with valid pps profiles or packet size settings. */
				if ((pps_profile_hndl != PRGC_NIL_PROFILE_HANDLE) || (use_average_pk_size))
					{
					/* At this point, only demands with both valid bps and valid pps        */
					/* profiles are eligible for information (objid + profiles) extraction. */
					
					/* The last thing left to check is the traffic start time - it is */
					/* possible that the traffic start time may invalidate the demand */
					if (op_ima_obj_attr_exists (demand_objid, "Traffic Start Time"))
						{
						op_ima_obj_attr_get (demand_objid, "Traffic Start Time", &per_demand_start_time); 
						} 
					else
						{
						per_demand_start_time = DEFAULT_TRAFFIC_START_TIME; 
						}
					
					/* If the user sets the "Traffic Start Time" attribute to "Never" or */ 
					/* if the demand is to start beyond end of sim, ignore this demand.  */
					if ((per_demand_start_time == NEVER_START) || 
						(per_demand_start_time >= sim_duration)) 
						{
						FRET (OPC_NIL); 
						}							
					
					/* All required tests passed - the traffic info on this demand */
					/* is worthy enough for being allocated and populated.         */
					demand_info_ptr = (OmsT_Traffic_Demand_Info*) op_prg_mem_alloc (
						sizeof (OmsT_Traffic_Demand_Info)); 
					demand_info_ptr->dmnd_objid = demand_objid;
					
					/* Mark that the traffic comes from a traffic */
					/* flow demand, not a VC demand.			  */
					demand_info_ptr->is_traffic_from_vc = OPC_FALSE; 
				
					/* Initialize the traffic mix. */
					demand_info_ptr->traffic_mix = -1.0;
					
					/* Retain the start time */
					demand_info_ptr->demand_start_time = per_demand_start_time; 
					
					if (profile_include_option == OMSC_RETURN_PROFILES)
						{
						demand_info_ptr->bps_profile_handle = bps_profile_hndl; 
						demand_info_ptr->pps_profile_handle = pps_profile_hndl;
						demand_info_ptr->pk_size_for_pps_profile = average_pk_size;
						}
					else
						{
						demand_info_ptr->bps_profile_handle = PRGC_NIL_PROFILE_HANDLE; 
						demand_info_ptr->pps_profile_handle = PRGC_NIL_PROFILE_HANDLE; 
						}
					}
				}
			}
		}

	FRET (demand_info_ptr); 
	}

static Boolean
oms_basetraf_traffic_on_vp_warn (Objid demand_objid, OpT_Int8 profile_include_option)
	{
	int			vc_type; 
	char		demand_name [128]; 
	Boolean 	ret_value; 
	
	/* This function assumes that the demand of demand_objid is an ATM VC or VP   */
	/* object with traffic defined on it. It checks if this VC object is actually */
	/* a VP, in which case a log will be generated to warn the user that traffic  */
	/* defined on VPs will be ignored (as opposed to traffic defined on VCs).     */
	/* This function returns TRUE if demand is indeed a VP - FALSE otherwise. 	  */
	FIN (oms_basetraf_traffic_on_vp_warn()); 
   
	/* Initializing */
	ret_value = OPC_FALSE; 
	strcpy (demand_name, ""); 
	
	/* Check if this VC demand is an (S)PVP. If so, we currently do not */
	/* support mapping traffic defined on a VP to a VC defined as part  */
	/* of the VP. Inform the user via a log entry. 						*/
	if (op_ima_obj_attr_exists (demand_objid, "PVX Type"))
		{
		op_ima_obj_attr_get_int32 (demand_objid, "PVX Type", &vc_type); 
		if (vc_type == PVP_CONNECTION)
			{
			/* Get the demand name so it can be mentioned in the log */
			if (op_ima_obj_attr_exists (demand_objid, "name"))
				{
				op_ima_obj_attr_get_str (demand_objid, "name", 256, demand_name); 
				}
			
			/* Write log only if the profiles are required     */
			/* (this is a way to ensure that the log will      */
			/* entered only once for each traffic flow, i.e.   */
			/* at most twice if the VP carries traffic in both */
			/* directions)									   */
			if (profile_include_option == OMSC_RETURN_PROFILES) 
				ams_basetraf_traffic_on_vp_ignored (demand_name); 
			
			ret_value = OPC_TRUE; 
			}
		}
	else if (op_ima_obj_attr_exists (demand_objid, "SPVX Type"))
		{
		op_ima_obj_attr_get_int32 (demand_objid, "SPVX Type", &vc_type); 
		if (vc_type == PVP_CONNECTION)
			{
			/* Get the demand name so it can be mentioned in the log */
			if (op_ima_obj_attr_exists (demand_objid, "name"))
				{
				op_ima_obj_attr_get_str (demand_objid, "name", 256, demand_name); 
				}
			
			/* Write log only if the profiles are required     */
			/* (this is a way to ensure that the log will      */
			/* entered only once for each traffic flow, i.e.   */
			/* at most twice if the VP carries traffic in both */
			/* directions)									   */
			if (profile_include_option == OMSC_RETURN_PROFILES) 
				ams_basetraf_traffic_on_vp_ignored (demand_name); 
			
			ret_value = OPC_TRUE; 
			}
		}
	
	FRET (ret_value); 
	}

static OmsT_Traffic_Demand_Info*
oms_basetraf_traffic_pvc_info_extract (Objid demand_objid, const char* traffic_direction_str, 
	OpT_Int8 profile_include_option /*OMSC_RETURN PROFILES or OMSC_DO_NOT_RETURN_PROFILES*/,
	double sim_duration, OmsT_Protocol protocol)
	{
	OmsT_Traffic_Demand_Info*	demand_info_ptr = OPC_NIL; 
	Objid						cmpd_objid;
    Compcode 					status = OPC_COMPCODE_FAILURE; 
	PrgT_Profile_Spec		  	bps_profile_spec; 
	PrgT_Profile_Handle 	  	bps_profile_hndl = PRGC_NIL_PROFILE_HANDLE;
	double						per_demand_start_time;
    double                      traffic_mix = -1.0; 
	double						total_bits = 0.0; 
	double						total_packets = 0.0;
    int	                        i; 
    int	                        num_classes = 0;
	char						tech_str [32];
	static Boolean				first_time = OPC_TRUE;
	static Boolean				include_traffic;
	
	/* If the demand of demand_objid is a VC demand carrying a traffic definition,   */
	/* this function will return in a data structure the demand objid, together with */
	/* handles to the traffic profile (only the bps profile available on VC demands).*/
	/* If the VC demand does not carry any traffic definition a NIL pointer will be  */
	/* returned. */
	FIN (oms_basetraf_traffic_pvc_info_extract (demand_objid, traffic_direction_str)); 

	/* Check if user wants the traffic on this to be considered.	*/
	if (first_time)
		{
		op_ima_sim_attr_get (OPC_IMA_TOGGLE, "Traffic from VC Loads", &include_traffic);
		first_time = OPC_FALSE;
		}

	if (!include_traffic)
		FRET (OPC_NIL);
	
	/* Ignore all connection demands which do not have Traffic Information.    */
	if (op_ima_obj_attr_exists (demand_objid, "Traffic Information") == OPC_FALSE)
		FRET (OPC_NIL); 
	
	/* Check if this demand's technology is ATM or Frame Relay. */
	op_ima_obj_attr_get_str (demand_objid, "technology", 32, tech_str);

	if (!(((protocol == OmsC_Protocol_ATM)&&(strstr(tech_str, "ATM") != OPC_NIL)) ||
		((protocol == OmsC_Protocol_FR)&&(strcmp(tech_str, "Frame Relay") == 0))))
		FRET (OPC_NIL);

	/* Get the traffic information compound objid. */
	op_ima_obj_attr_get (demand_objid, "Traffic Information", &cmpd_objid);

	/* Get the number of rows, each row correspons to a traffic class. */
	num_classes = op_topo_child_count (cmpd_objid, OPC_OBJTYPE_GENERIC);

    /* No Traffic Information specified. */
	if (num_classes <= 0)
		{
		FRET (OPC_NIL);
		}

	/* Loop through all the traffic classes and get the traffic profiles.  For   */
	/* now we will just add the per class profiles and create a total profile.   */
	/* We will not store or use any per class information.                       */
	for (i = 0; i < num_classes; i++)
		{
		double  tmp_bits = 0.0; 
		double  tmp_pkt_size = 0.0; 
		char    class_name [128] = "\0"; 
		Objid   row_objid;
		Objid   direction_objid;
		Objid   direction_child_objid;
		Boolean unload_tmp_profile = OPC_FALSE;
		PrgT_Profile_Handle	tmp_bps_profile_hndl = PRGC_NIL_PROFILE_HANDLE; 

		/* Get the i-th row object id. */
		row_objid = op_topo_child (cmpd_objid, OPC_OBJTYPE_GENERIC, i);

		/* Get the traffic class name */
		op_ima_obj_attr_get (row_objid, "Traffic Class", class_name); 
		printf ("ATM/FR: class name : %s\n", class_name);


		/* Do this for ATM only. Traffic mix is not supported on FR PVCs and  	*/
	    /* ATM FR PVCs.															*/
	    if ((i == 0) && (protocol == OmsC_Protocol_ATM) && 
			op_ima_obj_attr_exists (row_objid, "Traffic Mix"))
		    {
	    	/* Read the Traffic Mix info from the VC. 	*/
	    	op_ima_obj_attr_get_dbl (row_objid, "Traffic Mix" , &traffic_mix); 
	
		    /* Convert percents for Traffic Mix. */
	    	if (traffic_mix > 0.0)
		    	traffic_mix *= 0.01;
	    	}
       else	
	        {
	        traffic_mix = 0.0;
	        }

		/* Get the attribute corresponding to the LSP direction. */
		status = op_ima_obj_attr_get (row_objid, traffic_direction_str, &direction_objid);
		direction_child_objid = op_topo_child (direction_objid, OPC_OBJTYPE_GENERIC, 0);

		if (status == OPC_COMPCODE_FAILURE)
			{
			FRET (OPC_NIL);
			}

		/* Retrieve the corresponding load */
		status = op_ima_obj_attr_get (direction_child_objid, "Traffic Intensity", &bps_profile_spec); 

		if (status == OPC_COMPCODE_FAILURE)
		   {
		   FRET (OPC_NIL);
		   }

		/* Load the profile from the specs. */
		/* PV: removed reference to scaling factor */
		tmp_bps_profile_hndl =  prg_profile_load (bps_profile_spec);

		if (tmp_bps_profile_hndl == PRGC_NIL_PROFILE_HANDLE)
			{
			continue;
			}

		if (bps_profile_hndl == PRGC_NIL_PROFILE_HANDLE)
			{
			/* We do not have a total profile yet, initialize the total profile.  */
			bps_profile_hndl = tmp_bps_profile_hndl;
			}
		else 
			{
			/* We already have a total profile. Add the new profile to it. */

			if (tmp_bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
				{
				/* Store the old total profile handle */
				PrgT_Profile_Handle	old_bps_profile_hndl = bps_profile_hndl;

				/* Create a new total profile by merging it with the new profile. */
				bps_profile_hndl = prg_profiles_merge_bt (PrgC_Profile_Merge_Add, old_bps_profile_hndl, tmp_bps_profile_hndl,  
					PRGC_PROFILE_MERGE_OPT_START_TIME_FORCED);

				/* Unload the old total profile. */
				prg_profile_unload (old_bps_profile_hndl);
					}

				/* Indicate that we need to unload the tmp profile later. */
				unload_tmp_profile = OPC_TRUE;
			    }

		    /* We need to read the packet size infromation only for Frame Relay. ATM uses fixed cells. */
			if ((tmp_bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE) && (protocol == OmsC_Protocol_FR))
				{
                /* Get the total number of bits in the new profile. */
				tmp_bits = prg_profile_volume_get (tmp_bps_profile_hndl, PRGC_DATE_VALUE_UNDEFINED, 
				    PRGC_DATE_VALUE_UNDEFINED, PRGC_PROFILE_DATA_OPT_INCLUDE_UNDEFINED);

                /* Retrieve the packet size */
			    status = op_ima_obj_attr_get (direction_child_objid, "Average Packet Size", &tmp_pkt_size); 
			
                /* Sanity check. */
		        if (tmp_pkt_size <= 0.0)
			       {
			       tmp_pkt_size = 8189.0;
		           }
                 
				/* Update total bits/packets counters */
                if ((tmp_bits > 0.0) && (tmp_pkt_size > 0.0))
			       {
			       total_bits += tmp_bits;
                   total_packets += tmp_bits/(8.0 * tmp_pkt_size); 
		           }
				}

			if (unload_tmp_profile)
				{
				/* This is not needed anymore */
                prg_profile_unload (tmp_bps_profile_hndl);
				}
		 }

		
	if (bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
		{
		/* Check if this VC demand is an (S)PVP. If so, we currently do not */
		/* support mapping traffic defined on a VP to a VC defined as part  */
		/* of the VP. */
		if (oms_basetraf_traffic_on_vp_warn (demand_objid, profile_include_option))
			FRET (OPC_NIL); 
		
		/* The last thing left to check is the VC start time - it is possible */
		/* that the traffic start time (same as VC start time) may invalidate */
		/* the demand     */
		if (op_ima_obj_attr_exists (demand_objid, "Start Time"))
			{
			op_ima_obj_attr_get (demand_objid, "Start Time", &per_demand_start_time); 
			} 
		else
			{
			per_demand_start_time = DEFAULT_TRAFFIC_START_TIME; 
			}
		
		/* If the user sets the "Traffic Start Time" attribute to "Never" or */ 
		/* if the demand is to start beyond end of sim, ignore this demand.  */
		if ((per_demand_start_time == NEVER_START) || 
			(per_demand_start_time >= sim_duration)) 
			{
			FRET (OPC_NIL); 
			}

		demand_info_ptr = (OmsT_Traffic_Demand_Info*) op_prg_mem_alloc (
			sizeof (OmsT_Traffic_Demand_Info)); 
		demand_info_ptr->dmnd_objid = demand_objid;
	
	    /* Initialize the average packet size. */	
		demand_info_ptr->pk_size_for_pps_profile = (double) AMSC_ATM_CELL_SIZE;
			
		/* Mark that the traffic comes from a VC demand */
		demand_info_ptr->is_traffic_from_vc = OPC_TRUE; 
		
        /* Calculate the average packet size for frame relay PVCs only. */
	    /*	ATM uses a fixed packet size of 53 bytes.                   */
    	if (protocol == OmsC_Protocol_FR)
	 	    {
		    /* Calculate the average packet size */
            if ((total_bits > 0.0) && (total_packets > 0.0))
			    {
                demand_info_ptr->pk_size_for_pps_profile = total_bits/total_packets;
			    }
		    else
			    {
			    /* Use a default value in bits. */
			    demand_info_ptr->pk_size_for_pps_profile = 65512.0;
			   }
			}

		/* Retain the start time */
		demand_info_ptr->demand_start_time = per_demand_start_time;
		
		/* Store the traffic mix if not zero. */
		if (traffic_mix > 0.0)
			demand_info_ptr->traffic_mix = traffic_mix;
        else
		   	demand_info_ptr->traffic_mix = -1.0;
		
		if (profile_include_option == OMSC_RETURN_PROFILES)
			{
			demand_info_ptr->bps_profile_handle = bps_profile_hndl;
			/* For traffic-loaded ATM PVCs, the pps rate need not be specified */
			/* since the traffic is composed of fixed-size cells. 			   */
			demand_info_ptr->pps_profile_handle = PRGC_NIL_PROFILE_HANDLE;
			}
		else
			{
			demand_info_ptr->bps_profile_handle = PRGC_NIL_PROFILE_HANDLE; 
			demand_info_ptr->pps_profile_handle = PRGC_NIL_PROFILE_HANDLE; 
			}
		}
	
	FRET (demand_info_ptr); 
	}
	

static OmsT_Traffic_Demand_Info*
oms_basetraf_traffic_lsp_info_extract (Objid lsp_objid, double sim_duration, OmsT_Protocol protocol)
	{
	OmsT_Traffic_Demand_Info*	demand_info_ptr = OPC_NIL; 
	Objid						cmpd_objid; 
	Objid			            setup_params_objid; 
	Compcode 					status = OPC_COMPCODE_FAILURE; 
	PrgT_Profile_Spec		  	bps_profile_spec; 
	PrgT_Profile_Handle 	  	bps_profile_hndl = PRGC_NIL_PROFILE_HANDLE;
	double						per_demand_start_time;
	double						total_bits = 0.0; 
	double						total_packets = 0.0; 
	int                         i; 
	int                         num_classes = 0; 	
	char						tech_str [32];
	static Boolean				first_time = OPC_TRUE;
	static Boolean				include_traffic;	
	
	/* If the path object is an LSP carrying a traffic definition, this function will  */
	/* return in a data structure the lsp objid, together with handles to the traffic  */
	/* profile (only the bps profile available on lsp demands). If the LSP demand does */ 
	/* not carry any traffic definition a NIL pointer will be returned.                */
	FIN (oms_basetraf_traffic_lsp_info_extract (<arg>));

	/* Check if user wants the traffic on this to be considered.	*/
	if (first_time)
		{
		op_ima_sim_attr_get (OPC_IMA_TOGGLE, "Traffic from LSP Loads", &include_traffic);
		first_time = OPC_FALSE;
		}

	if (!include_traffic)
		FRET (OPC_NIL);

	/* Ignore all path objects which do not have Traffic Information.    */
	if (op_ima_obj_attr_exists (lsp_objid, "Traffic Information") == OPC_FALSE)
		FRET (OPC_NIL); 

	/* Check if this path's technology is MPLS. */
	op_ima_obj_attr_get_str (lsp_objid, "technology", 32, tech_str);

	if (!((protocol == OmsC_Protocol_IP)&&(strstr(tech_str, "MPLS") != OPC_NIL)))
		FRET (OPC_NIL);

	/* Check if there is any traffic specified on the LSP. */
	if (op_ima_obj_attr_get_objid (lsp_objid, "Traffic Information", &cmpd_objid) == OPC_COMPCODE_FAILURE)
		{
		FRET (OPC_NIL);
		}
	else
		{
		/* Get the number of rows, each row correspons to a traffic class. */
		num_classes = op_topo_child_count (cmpd_objid, OPC_OBJTYPE_GENERIC);

		/* No Traffic Information specified. */
		if (num_classes <= 0)
			{
			FRET (OPC_NIL);
			}

		/* Loop through all the traffic classes and get the traffic profiles.  For   */
		/* now we will just add the per class profiles and create a total profile.   */
		/* We will not store or use any per class information.                       */
		for (i = 0; i < num_classes; i++)
			{
			double  tmp_bits = 0.0; 
			double  tmp_pkt_size = 0.0; 
			char    class_name [128] = "\0";
			Objid   row_objid;
			Objid   direction_objid;
			Objid   direction_child_objid;
			Boolean unload_tmp_profile = OPC_FALSE;
			PrgT_Profile_Handle	tmp_bps_profile_hndl = PRGC_NIL_PROFILE_HANDLE; 

			/* Get the i-th row object id. */
            row_objid = op_topo_child (cmpd_objid, OPC_OBJTYPE_GENERIC, i);

            /* Get the traffic class name */
            op_ima_obj_attr_get (row_objid, "Traffic Class", class_name); 
			printf ("LSP: class name : %s\n", class_name);

		
			/* Get the attribute corresponding to the LSP direction. */
            status = op_ima_obj_attr_get (row_objid, "A -> B", &direction_objid);
			direction_child_objid = op_topo_child (direction_objid, OPC_OBJTYPE_GENERIC, 0);

			if (status == OPC_COMPCODE_FAILURE)
				{
				FRET (OPC_NIL);
				}

            /* Retrieve the corresponding load */
			status = op_ima_obj_attr_get (direction_child_objid, "Traffic Intensity", &bps_profile_spec); 

			if (status == OPC_COMPCODE_FAILURE)
			   {
			   FRET (OPC_NIL);
			   }

            /* Load the profile from the specs. */
			/* PV: removed reference to scaling factor */
           tmp_bps_profile_hndl =  prg_profile_load (bps_profile_spec);

			if (tmp_bps_profile_hndl == PRGC_NIL_PROFILE_HANDLE)
				{
				continue;
				}

			if (bps_profile_hndl == PRGC_NIL_PROFILE_HANDLE)
				{
				/* We do not have a total profile yet, initialize the total profile.  */
   			    bps_profile_hndl = tmp_bps_profile_hndl;
				}
			else 
				{
                /* We already have a total profile. Add the new profile to it. */

				if (tmp_bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
					{
					/* Store the old total profile handle */
                    PrgT_Profile_Handle	old_bps_profile_hndl = bps_profile_hndl;

					/* Create a new total profile by merging it with the new profile. */
					bps_profile_hndl = prg_profiles_merge_bt (PrgC_Profile_Merge_Add, old_bps_profile_hndl, tmp_bps_profile_hndl,  
						PRGC_PROFILE_MERGE_OPT_START_TIME_FORCED);

                   	/* Unload the old total profile. */
					prg_profile_unload (old_bps_profile_hndl);
					}

				/* Indicate that we need to unload the tmp profile later. */
				unload_tmp_profile = OPC_TRUE;
			    }

			if (tmp_bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
				{
                /* Get the total number of bits in the new profile. */
				tmp_bits = prg_profile_volume_get (tmp_bps_profile_hndl, PRGC_DATE_VALUE_UNDEFINED, 
				    PRGC_DATE_VALUE_UNDEFINED, PRGC_PROFILE_DATA_OPT_INCLUDE_UNDEFINED);

                /* Retrieve the packet size */
			    status = op_ima_obj_attr_get (direction_child_objid, "Average Packet Size", &tmp_pkt_size); 
			
                /* Sanity check. */
		        if (tmp_pkt_size <= 0.0)
			       {
			       tmp_pkt_size = 1500.0;
		           }
                 
				/* Update total bits/packets counters */
                if ((tmp_bits > 0.0) && (tmp_pkt_size > 0.0))
			       {
			       total_bits += tmp_bits;
                   total_packets += tmp_bits/(8.0 * tmp_pkt_size); 
		           }

				if (unload_tmp_profile)
					{
					/* This is not needed anymore */
	                prg_profile_unload (tmp_bps_profile_hndl);
					}
				}
		 }
		
		
		if (bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
			{
			/* Check the LSP start time - it is possible that the traffic */
			/* start time may invalidate the lsp.                         */
			if (op_ima_obj_attr_exists (lsp_objid, "Setup Parameters"))
				{
				op_ima_obj_attr_get (lsp_objid, "Setup Parameters", &cmpd_objid);
				setup_params_objid = op_topo_child (cmpd_objid, OPC_OBJTYPE_GENERIC, 0); 
			
				op_ima_obj_attr_get (setup_params_objid, "Start Time", &per_demand_start_time); 
				} 
			else
				{
				per_demand_start_time = DEFAULT_TRAFFIC_START_TIME; 
				}
		
			/* If the user sets the "Traffic Start Time" attribute to "Never" or */ 
			/* if the demand is to start beyond end of sim, ignore this demand.  */
			if ((per_demand_start_time == NEVER_START) || 
				(per_demand_start_time >= sim_duration)) 
				{
				FRET (OPC_NIL); 
				}

			demand_info_ptr = (OmsT_Traffic_Demand_Info*) op_prg_mem_alloc (
				sizeof (OmsT_Traffic_Demand_Info)); 
			demand_info_ptr->dmnd_objid = lsp_objid;
	
			/* Mark that the traffic comes from an LSP. */
			demand_info_ptr->is_traffic_from_vc = OPC_TRUE;

		    /* Calculate the average packet size */
            if ((total_bits > 0.0) && (total_packets > 0.0))
			    {
                demand_info_ptr->pk_size_for_pps_profile = total_bits/total_packets;
			    }
		    else
			    {
			    /* Use a default value in bits. */
			    demand_info_ptr->pk_size_for_pps_profile = 12000.0;
			   }

			/* Retain the start time */
			demand_info_ptr->demand_start_time = per_demand_start_time;
		
			/* For traffic-loaded LSPs, the pps rate need not be specified     */
			/* since it will be deduced from the average packet size settings. */
			demand_info_ptr->bps_profile_handle = bps_profile_hndl;
			demand_info_ptr->pps_profile_handle = PRGC_NIL_PROFILE_HANDLE;
			}
	
		}
	FRET (demand_info_ptr);
	
	}



OMSC_EXPORT void
oms_basetraf_demand_dest_list_get (Objid node_objid, OmsT_Protocol protocol, 
	List* out_dmnd_list_ptr, double sim_duration)
	{
	int 							dest_count, i, num_nodes_associated;
	Objid 							demand_objid, far_end_objid; 
	Objid 							lsp_objid; 
	OmsT_Traffic_Demand_Info* 		demand_to_dest_info_ptr; 
	char							tech_str [32];
	Boolean							condition;

	/* Returns a list of objids of demands    */
	/* originating in the node of node_objid. */	
	FIN (oms_basetraf_demand_dest_list_get (node_objid, out_dmnd_list_ptr));

	/* No need to do this for Frame Relay since there are no FR flows. */
	if (protocol != OmsC_Protocol_FR)
	    {
	    dest_count = op_topo_assoc_count(node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_DEMAND_FLOW);
	
		/* Loop over all outgoing traffic flow demands, and collect their object ids */
		/* in a list, if their technology field matches the protocol of interest.    */
	    for (i = 0; i < dest_count; i++)
			{
			/* Explore all traffic demands that point out of our node (of node_objid) */
			demand_objid = op_topo_assoc (node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_DEMAND_FLOW, i);
			
			op_ima_obj_attr_get_toggle (demand_objid, "condition", &condition);
			if (condition == OPC_BOOLINT_DISABLED)
				continue;

			/* Get the node of the far end of this demand object. Remember that */
			/* here we parse all traffic demands outgoing from this node - thus */
			/* there must be a node at the opposite end of the demand from this */
			/* node. 															*/

			/* Before getting a destination object ID, get the demand type.		*/
			/* This is because IP Multicast Demands do not have a destination.	*/
			/* In that case, set the destination to 0.							*/
			op_ima_obj_attr_get_str (demand_objid, "technology", 32, tech_str); 
	
			far_end_objid = (strcmp(tech_str, "IP Multicast") == 0) ? OMSC_BASETRAF_MCAST_DEST_OBJID :
				op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0); 

			/* We cannot allow a node to send traffic to itself, even if the user has configured it.	*/
			if (far_end_objid == node_objid)
				continue;
	    
			/* For each of the demands considered, extract objid and bps/pps profiles.    */
			/* If the demands are not eligible (i.e. they do not have the protocol of     */
			/* interest OR they have at least one invalid traffic profile) no information */
			/* will be returned in demand_to_dest_info_ptr */
			demand_to_dest_info_ptr = oms_basetraf_traffic_flow_info_extract (demand_objid, protocol, 
			OMSC_RETURN_PROFILES, sim_duration); 
		
			/* Check the information returned - if valid, it will be included */
			/*  in a list of demands that will undergo further parsing.       */
			if (demand_to_dest_info_ptr != OPC_NIL)
				{
				demand_to_dest_info_ptr->far_end_objid = far_end_objid;
						
				/* Insert the traffic flow information into the list */ 
				/* reserved for outgoing traffic-carrying demands.   */
				op_prg_list_insert (out_dmnd_list_ptr, demand_to_dest_info_ptr, OPC_LISTPOS_TAIL);
				}
		
			} /* end loop over all outgoing traffic flow demands */
		}
	
	/* Additionally, if the protocol of interest is ATM */
	/* or FR we need to look for traffic-loaded PVCs.   */
	if ((protocol == OmsC_Protocol_ATM) || (protocol == OmsC_Protocol_FR))
		{
		/* Traffic outbound from this node can be defined in two ways on the PVC demand:     */
		/* 1. If this node is the source of the PVC, Outgoing Traffic will be outbound       */
		/* 2. If this node is the destination of the PVC, Incoming Traffic will be outbound  */
		/* Whether this node is source or destination for the PVC depends on the way the PVC */
		/* was laid out initially in the network: the first node to attach is the source.    */
		
		/* Situation 1: this node is the source of the PVC */
		dest_count = op_topo_assoc_count (node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_DEMAND_CONN); 
		
		for (i = 0; i < dest_count; i++)
			{
			demand_objid = op_topo_assoc (node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_DEMAND_CONN, i); 
			
			/* Get the node of the far end of this demand object. Remember that */
			/* here we parse all traffic demands outgoing from this node - thus */
			/* there must be a node at the opposite end of the demand from this */
			/* node. 															*/
			far_end_objid = op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_IN,	OPC_OBJTYPE_NDFIX, 0);
			
			/* We cannot allow a node to send traffic to itself, even if the user has configured it.	*/
			if (far_end_objid == node_objid)
				continue;

			/* Check if there is any traffic specified under "Outgoing Traffic" */
			//demand_to_dest_info_ptr = oms_basetraf_traffic_pvc_info_extract (demand_objid, "Outgoing Traffic", 
			demand_to_dest_info_ptr = oms_basetraf_traffic_pvc_info_extract (demand_objid, "A -> B", 
				OMSC_RETURN_PROFILES, sim_duration, protocol);

			/* If there is any traffic specified (i.e. traffic profiles are valid), */
			/* insert the demand information (objid + traffic profiles) in a list   */
			/* for later consideration. */
			if (demand_to_dest_info_ptr != OPC_NIL)
				{ 
				demand_to_dest_info_ptr->far_end_objid = far_end_objid; 
				 
				/* Insert the traffic flow information into the list */ 
				/* reserved for outgoing traffic-carrying demands.   */
				op_prg_list_insert (out_dmnd_list_ptr, demand_to_dest_info_ptr, OPC_LISTPOS_TAIL);
				}
			
			} /* end for */
		
		
	   	/* Situation 2: this node is the destination of the PVC */
		dest_count = op_topo_assoc_count (node_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_DEMAND_CONN); 
	
		for (i = 0; i < dest_count; i++)
			{
			demand_objid = op_topo_assoc (node_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_DEMAND_CONN, i);
			
			/* Get the node of the far end of this demand object. Remember that */
			/* here we parse all traffic demands outgoing from this node - thus */
			/* there must be a node at the opposite end of the demand from this */
			/* node. 															*/
			far_end_objid = op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0); 
			
			/* We cannot allow a node to send traffic to itself, even if the user has configured it.	*/
			if (far_end_objid == node_objid)
				continue;	
		
			/* Check if there is any traffic specified under "Incoming Traffic" */
			demand_to_dest_info_ptr = oms_basetraf_traffic_pvc_info_extract (demand_objid, "B -> A", 
				OMSC_RETURN_PROFILES, sim_duration, protocol);

			/* If there is any traffic specified (i.e. traffic profiles are valid), */
			/* insert the demand information (objid + traffic profiles) in a list   */
			/* for later consideration. */
			if (demand_to_dest_info_ptr != OPC_NIL)
				{
				demand_to_dest_info_ptr->far_end_objid = far_end_objid;
				
				/* Insert the traffic flow information into the list */ 
				/* reserved for outgoing traffic-carrying demands.   */
				op_prg_list_insert (out_dmnd_list_ptr, demand_to_dest_info_ptr, OPC_LISTPOS_TAIL);
				}
			
			} /* end for */	
		} /* end if ((protocol == OmsC_Protocol_ATM) || (protocol == OmsC_Protocol_FR)) */

	/* If the protocol of interest is IP we need to look for traffic-loaded LSPs. */
	if (protocol == OmsC_Protocol_IP)
		{
		/* MPLS LSPs are unidirectional. Only the outgoing LSPs need to be considered.  */
		dest_count = op_topo_assoc_count (node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PATH);

		for (i = 0; i < dest_count; i++)
			{
			lsp_objid = op_topo_assoc (node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PATH, i); 
			
			/* Determine node at other end of the path.	This is a two-step process. */
			/* Get the number of nodes associated with this LSP				*/	
	        num_nodes_associated = op_topo_assoc_count (lsp_objid, 
				OPC_TOPO_ASSOC_THROUGH, OPC_OBJMTYPE_ALL);
		
	        /* Get object ID of the Egress of this LSP						*/
	        far_end_objid= op_topo_assoc (lsp_objid, OPC_TOPO_ASSOC_THROUGH, OPC_OBJMTYPE_ALL, (num_nodes_associated - 1));
					
			/* We cannot allow a node to send traffic to itself, even if the user has configured it.	*/
			if (far_end_objid == node_objid)
				continue;	
			
			/* Check if there is any traffic specified under "Traffic Infromation". */
			demand_to_dest_info_ptr = oms_basetraf_traffic_lsp_info_extract (lsp_objid, 
				sim_duration, protocol);

			/* If there is any traffic specified (i.e. traffic profiles are valid), */
			/* insert the lsp information (objid + traffic profiles) in a list for  */
			/* later consideration. */
			if (demand_to_dest_info_ptr != OPC_NIL)
				{
				demand_to_dest_info_ptr->far_end_objid = far_end_objid;

				/* Insert the traffic flow information into the list */ 
				/* reserved for outgoing traffic-carrying demands.   */
				op_prg_list_insert (out_dmnd_list_ptr, demand_to_dest_info_ptr, OPC_LISTPOS_TAIL);
				}
			
			} /* end for */
		}

	
	FOUT; 
	}


OMSC_EXPORT void
oms_basetraf_demand_src_list_get (Objid node_objid, OmsT_Protocol protocol, 
	List* in_dmnd_list_ptr, double sim_duration)
	{
	int src_count, i;
	Objid demand_objid; 
	OmsT_Traffic_Demand_Info* demand_to_src_info_ptr; 
	Boolean 				condition;	

	/* Returns a list of objids of demands */
	/* incident on the node of node_objid  */
    FIN(oms_basetraf_demand_src_list_get(node_objid, in_dmnd_list_ptr));

	/* Ignore destination to source tracers for ATM and FR domains */
	if ((protocol == OmsC_Protocol_ATM) || (protocol == OmsC_Protocol_FR))
		FOUT;
	
	src_count = op_topo_assoc_count (node_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_DEMAND_FLOW); 	
	
	/* Loop over all traffic demands that point into our node - collect their object */
	/* ids in a list, if their technology fields matches the protocol of interest.   */
	for(i = 0; i < src_count; i++)
		{
		/* Explore all demands that point into our node (of node_objid) */
		demand_objid = op_topo_assoc(node_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_DEMAND_FLOW, i);

		op_ima_obj_attr_get_toggle (demand_objid, "condition", &condition);
		if (condition == OPC_BOOLINT_DISABLED)
			continue;
		
		/* For each of the demands considered, extract objid and bps/pps profiles.    */
		/* If the demands are not eligible (i.e. they do not have the protocol of     */
		/* interest OR they have at least one invalid traffic profile) no information */
		/* will be returned in demand_to_dest_info_ptr. In this case (dest->src flows)*/
		/* we do not need the information contained in traffic profiles.              */
		demand_to_src_info_ptr = oms_basetraf_traffic_flow_info_extract (demand_objid, protocol, 
			OMSC_DO_NOT_RETURN_PROFILES, sim_duration); 
		
		/* Check the information returned - if valid, it will be included */
		/*  in a list of demands that will undergo further parsing.       */
		if (demand_to_src_info_ptr != OPC_NIL)
			{
			/* Get the node of the far end of this demand object. Remember that */
			/* here we parse all traffic demands incoming into this node - thus */
			/* there must be a node at the opposite end of the demand from this */
			/* node. 															*/
			demand_to_src_info_ptr->far_end_objid = op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_OUT, 
				OPC_OBJTYPE_NDFIX, 0); 
			
			/* Insert the traffic flow information into the list */ 
			/* reserved for incoming traffic-carrying demands.   */
			op_prg_list_insert (in_dmnd_list_ptr, demand_to_src_info_ptr, OPC_LISTPOS_TAIL);
			}
		} /* end loop over all incoming traffic flow demands */

	FOUT; 
	}
	

/***** Utility functions; *****/
/***** NOTE: These do not belong in Oms_Basetraf but are temporarily located here *****/
/***** for convenience. They have been named with appropriate prefixes for relocation*****/
/***** into other oms packages. 													 *****/

OMSC_EXPORT void
oms_prg_string_replace (char** work_str, char* rep_str)
	{
	FIN (oms_prg_string_replace (work_str, rep_str));

	if ((*work_str) != OPC_NIL)
		{
		op_prg_mem_free ((*work_str));
		}

	(*work_str) = (char*) op_prg_mem_alloc (strlen (rep_str) + 1);
	sprintf ((*work_str), "%s", rep_str);

	FOUT;
	}


OMSC_EXPORT int
oms_topo_node_addr_comp (const void* node_addr_ptr1, const void* node_addr_ptr2)
	{
	OmsT_Basetraf_Node_Addr			*naptr1, *naptr2;
	
	/* Comparator functions for addressses; */
	/* comparison based on objid; used to sort list of hnames. */
	FIN (oms_topo_node_addr_comp (node_addr_ptr1, node_addr_ptr2))

	naptr1 = (OmsT_Basetraf_Node_Addr*) node_addr_ptr1;
	naptr2 = (OmsT_Basetraf_Node_Addr*) node_addr_ptr2;
	
	if (naptr1->objid < naptr2->objid)
		{
		FRET (1);
		}
	else if (naptr1->objid > naptr2->objid)
		{
		FRET (-1);
		}
	else
		{
		FRET (0);
		}
	}

OMSC_EXPORT void
oms_basetraf_event_print (OmsT_Basetraf_Event* traf_event_ptr)
	{
	char					msg0[512];

	/** Print out a traf event.  Intended for use with the "basetraf" 		 **/
	/** ODB label in oms_basetraf_agenda_build (headings will be pre-printed)**/
	FIN (oms_basetraf_event_print (traf_event_ptr));

	if (traf_event_ptr->end_time == OMSC_BASETRAF_DEST_TO_SRC_EVENT)
		{
		/* This is a destination to src traf event. */
		sprintf (msg0, "Sending dest to src packet at (%f)", traf_event_ptr->start_time);
		op_prg_odb_print_minor (msg0, OPC_NIL);
		}
	else if (traf_event_ptr->end_time - traf_event_ptr->start_time > 0)
		{
		sprintf (msg0, "%20.5f %19.5f %19.3f %19.3f",
			traf_event_ptr->start_time,
			traf_event_ptr->end_time,
			traf_event_ptr->bits_per_sec,
			traf_event_ptr->packets_per_sec);
		op_prg_odb_print_minor (msg0, OPC_NIL);	
		}
	else
		{
		sprintf (msg0, "Negative or 0 length interval at time: %.5f", traf_event_ptr->start_time);
		op_prg_odb_print_minor (msg0, OPC_NIL);	
		}

	FOUT
	}


OMSC_EXPORT Compcode
oms_basetraf_next_event_schedule (OmsT_Basetraf_Agenda* agenda_ptr)
	{
	/* Schedule the execution of the next traffic event for the calling 	*/
	/* process. Returns a success/failure code depending on whether an 		*/
	/* event was possible.													*/	
	/* Events cannot be scheduled once the agenda is exhausted. 			*/
	FIN (oms_basetraf_next_event_schedule (agenda_ptr))

	/* Advance the event index to point to the next event to be executed. 	*/
	/* This field should be initialized to -1 prior to the first event. 	*/
	agenda_ptr->event_index++;

	/* Make sure we don't run past the end of the agenda. */
	if (agenda_ptr->event_index < agenda_ptr->event_count)
		{
		/* schedule the event for the calling process. Since this is a self	*/
	    /* interrupt it will go to this process even if it is not the root 	*/
		/* process in the module. Use the interrupt code to indicate this 	*/
		/* event was scheduled by oms_basetraf.								*/
        op_intrpt_schedule_self (agenda_ptr->event_ptr_array [agenda_ptr->event_index]->start_time,
			OPC_INT_INFINITY /* This event is being sched by oms_basetraf */ );

		FRET (OPC_COMPCODE_SUCCESS);
		}
	else
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	}


OMSC_EXPORT OmsT_Basetraf_Event*
oms_basetraf_event_data_get (OmsT_Basetraf_Agenda* agenda_ptr)
	{
	/* Provide the traffic event that is next in line for execution in the 	*/
	/* given agenda. Caller is responsible for implementing the event. 		*/
	FIN (oms_basetraf_event_data_get (agenda_ptr))

	/* guard against calls to this function after the agenda has been exhausted. */
	if (agenda_ptr->event_index < agenda_ptr->event_count)
		{
		FRET (agenda_ptr->event_ptr_array [agenda_ptr->event_index]);
		}
	else
		{
		FRET (OPC_NIL);
		}
	}


OMSC_EXPORT void
oms_basetraf_pkt_dest_process (Packet* bgutil_pkptr, 
	Stathandle local_incoming_ete_stathandle,
	Stathandle per_protocol_tracer_ete_stathandle)
	{
	double							ete_delay;
	double							bgutil_bandwidth;
	double	                        current_time; 
	Stathandle*						ete_stathndl_ptr = OPC_NIL;
	OmsT_Bgutil_Tracer_Packet_Info*	trc_pkt_info_ptr;
	OmsT_Basetraf_Demand_Stat_Info* stat_info_ptr = OPC_NIL;

	
	/** Handles tracer packets destined for this node. The packets		**/
	/** have served their purpose, so instead of forwarding them to		**/
	/** the oms_basetraf_src model, we can safely destroy them here.	**/
	/** Write the ETE statistics before destroying the tracer packets	**/
	FIN (oms_basetraf_pkt_dest_process (bgutil_pkptr, local_incoming_ete_stathandle,
		per_protocol_tracer_ete_stathandle, dest_node_objid));

	/* Get the current time. */
	current_time = op_sim_time ();
	
	/* Calculate the end to end delay incurred by this 	*/
	/* tracer packet.									*/
    ete_delay = current_time - op_pk_creation_time_get (bgutil_pkptr);
	
	/* Get the tracer packet information.  */
	op_pk_nfd_get (bgutil_pkptr, "trac_pkt_info_ptr", &trc_pkt_info_ptr);

	/* Retrieve the bandwidth that this tracer packet 	*/
	/* carries. Do not record the ete stat if the 		*/
	/* bandwidth is zero.								*/
	bgutil_bandwidth = trc_pkt_info_ptr->bandwidth;

	/* If the bandwidth is equal to or lesser than 0.0	*/
	/* it does not represent the end to end delay due	*/
	/* to background utilization. The value will not be */
	/* lesser than zero, but it could be equal to 0.0	*/
	/* for the tracer packets that are sent out to make	*/
	/* sure that the background utilization expires 	*/
	/* the specified interval.							*/
	if (bgutil_bandwidth > 0.0)
		{
		/* Get the stathandles embedded in the tracer packet. */
		ete_stathndl_ptr = trc_pkt_info_ptr->ete_delay_stathandle_ptr;

		/* Check for the validity of the stathandle pointer.*/
		/* write out the statistic only if it is valid.		*/
		if (ete_stathndl_ptr != OPC_NIL)
			{
			/* Write out the local end to end delay statistic	*/
			/* for packets originating from the node where this */
			/* tracer packet originated.						*/
			op_stat_write (*ete_stathndl_ptr, ete_delay);
			}
	
		/* Write the local stat for the packet coming in.	*/
		op_stat_write (local_incoming_ete_stathandle, ete_delay);

		/* Write out the per-protocol tracer end to end delay.	*/
		op_stat_write (per_protocol_tracer_ete_stathandle, ete_delay);
		}

	/* Cache the stat_info_ptr. */
	if (trc_pkt_info_ptr->conversation_info != OPC_NIL)
		stat_info_ptr = trc_pkt_info_ptr->conversation_info->stat_info_ptr;
	
	/* Update the traffic received stats. */
    if (stat_info_ptr != OPC_NIL)
		{
        OmsT_Bgutil_Routed_State*   received_bg_routed_state;

	    /* Obtain the global received routed state.  */
		/* Create a new state if one does not exist. */
   	    received_bg_routed_state = 
			oms_bgutil_demand_received_stat_routed_state_get (OPC_TRUE);	
		
		oms_bgutil_stats_update_for_flow (
			trc_pkt_info_ptr->conversation_info->demand_objid, 
			&stat_info_ptr->last_received_stat_update_time,	
	    	received_bg_routed_state, OPC_NIL, &stat_info_ptr->traff_receiv_pps_hndl, 
			OPC_NIL,  &stat_info_ptr->traff_receiv_bps_hndl);
	
		/* Update the last stat write time. */
		stat_info_ptr->last_received_stat_update_time = current_time;
		
		/* Write the traffic received statistics. */
		op_stat_write (stat_info_ptr->traff_receiv_bps_hndl, 1.0);
		op_stat_write (stat_info_ptr->traff_receiv_bps_hndl, 0.0);
		op_stat_write (stat_info_ptr->traff_receiv_pps_hndl, 1.0);
		op_stat_write (stat_info_ptr->traff_receiv_pps_hndl, 0.0);
		
		/* Update the global received routed state. */
    	oms_bgutil_new_tracer_info_update (received_bg_routed_state, OPC_NIL, 
			current_time, 1.0, OPC_NIL, OPC_NIL, OPC_NIL, OmsC_Bgutil_Get_Prev,
			trc_pkt_info_ptr);
		}
	
	/* Free the memory used by the bgutil info struct. The op_pk_destroy  */
	/* will not free this piece of memory because it has previously been  */
	/* accessed by op_pk_nfd_get.                                         */ 
	oms_basetraf_support_tracer_pk_dealloc_proc (trc_pkt_info_ptr); 
	
	FOUT;
	}

OMSC_EXPORT void
oms_basetraf_demand_pkt_dest_handle (Packet* demand_pkptr, 
	Stathandle local_incoming_ete_stathandle,
	Stathandle per_protocol_tracer_ete_stathandle)
	{
	double							ete_delay;
	double                          jitter;
	double                          packet_size;
	double                          current_time;

	Stathandle *                     ete_stathndl_ptr = OPC_NIL;
	OmsT_Demand_Packet_Info *        demand_info = OPC_NIL;
	OmsT_Bgutil_Routed_State*        received_bg_state_ptr = OPC_NIL;
	OmsT_Basetraf_Demand_Stat_Info*  stat_info_ptr = OPC_NIL;
	
	/** Handles demand packets destined for this node. The packets		**/
	/** have served their purpose, so instead of forwarding them to		**/
	/** the oms_basetraf_src model, we can safely destroy them here.	**/
	/** Write the ETE statistics before destroying the demand packets	**/
	FIN (oms_basetraf_demand_pkt_dest_handle (demand_pkptr, local_incoming_ete_stathandle, per_protocol_tracer_ete_stathandle));
	
    op_pk_nfd_access (demand_pkptr, (char *)"demand_info_ptr", &demand_info);

    /* Sanity checks. */
	if (demand_info == OPC_NIL)
		{
		FOUT;
        }
	
	if (demand_info->conversation_info_ptr == OPC_NIL)
		{
		FOUT;
		}

    /* Get the current time. */ 
	current_time = op_sim_time ();
		
	/* Calculate the ETE delay incurred by this demand packet. */
	ete_delay = current_time - op_pk_creation_time_get (demand_pkptr);
	
    /* Cache the stat_info_ptr. */
	stat_info_ptr = demand_info->conversation_info_ptr->stat_info_ptr;
	
    /* Update the demand statistics. */
	if (stat_info_ptr != OPC_NIL)
		{
	    /* Write the delay statistics. */	
    	op_stat_write (stat_info_ptr->ete_delay_hndl, ete_delay);

		if (stat_info_ptr->last_delay_value >= 0.0)
           {
		   /* Calculate jitter as the absolute value of the difference */
		   /* between delays of two consecutive packets.               */           
		   jitter = stat_info_ptr->last_delay_value - ete_delay; 
		   if (jitter < 0.0) 
			   jitter = -1.0 * jitter;
		   
		   /* Write the jitter statistics. */
		   op_stat_write (stat_info_ptr->jitter_hndl, jitter);
           }
		
		/* Store the last delay value. */
        stat_info_ptr->last_delay_value = ete_delay;

		/** Update the traffic sent/received stats. **/
		
        /* Obtain the packet_size.*/
		packet_size = demand_info->pk_size;

		/* Get the received bgutil traffic state. Do not create one if it does not exist. */
	    received_bg_state_ptr = oms_bgutil_demand_received_stat_routed_state_get (OPC_FALSE);

		/* Update bgutil statistics. */
		oms_bgutil_stats_update_for_flow (
			demand_info->conversation_info_ptr->demand_objid, 
			&stat_info_ptr->last_received_stat_update_time,	
	    	received_bg_state_ptr, OPC_NIL, &stat_info_ptr->traff_receiv_pps_hndl, 
			OPC_NIL,  &stat_info_ptr->traff_receiv_bps_hndl);
		
		/* Update the last stat write time. */
		stat_info_ptr->last_received_stat_update_time = current_time;
		
		/* Write the traffic received statistics. */
		op_stat_write (stat_info_ptr->traff_receiv_bps_hndl, packet_size);
		op_stat_write (stat_info_ptr->traff_receiv_bps_hndl, 0.0);
		op_stat_write (stat_info_ptr->traff_receiv_pps_hndl, 1.0);
		op_stat_write (stat_info_ptr->traff_receiv_pps_hndl, 0.0);
		}

    /* Get the source stathandle embedded in the conversation info. */
	ete_stathndl_ptr = demand_info->conversation_info_ptr->ete_delay_stathandle_ptr;

	/* Check for the validity of the stathandle pointer.*/
	/* write out the statistic only if it is valid.		*/
	if (ete_stathndl_ptr != OPC_NIL)
		{
		/* Write out the local end to end delay statistic	*/
		/* for packets originating from the node where this */
		/* demand packet originated.						*/
		op_stat_write (*ete_stathndl_ptr, ete_delay);
		}
	
	/* Write the local stat for the packet coming in.	*/
	op_stat_write (local_incoming_ete_stathandle, ete_delay);

	/* Write out the per-protocol tracer end to end delay.	*/
	op_stat_write (per_protocol_tracer_ete_stathandle, ete_delay);
   
	FOUT;
	}


OMSC_EXPORT void
oms_basetraf_demand_endsim_stats_update (void * state_ptr, int code)
	{
	int			num_demands;
	int			i;

	OmsT_Bgutil_Routed_State*         received_bg_routed_state = OPC_NIL;
	OmsT_Bgutil_Routed_State*         sent_bg_routed_state = OPC_NIL;
	OmsT_Basetraf_Demand_Stat_Info*   stat_info_ptr = OPC_NIL;
    OmsT_Basetraf_Conversation_Info*  conversation_ptr = OPC_NIL;

	
    static List      demand_list;
	static Boolean   first_call = OPC_TRUE;
	
    /** This procedure's purpose is to schedule procedure call intrpts 	**/
	/** for the end of simluation which will update the statistics of 	**/
	/** demands that use background utilization.						**/
	FIN (oms_basetraf_demand_endsim_stats_update (<args>));

	if (first_call)
	   {
	   op_prg_list_init (&demand_list);  

	   /* Schedule and endsim interrupt for final stats update. */	   
       op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 
		  -1, oms_basetraf_demand_endsim_stats_update, VOSC_NIL);

	   /* Make sure this is not executed again. */
	   first_call = OPC_FALSE;
	   }	 

    if ((state_ptr == VOSC_NIL) && (code == -1))
		{
        /* This is the ENDSIM call that was scheduled */
		/* in the first call to this function.        */

		/* Get the number of active demands. */
        num_demands = op_prg_list_size (&demand_list);
	
		/* Get the global bgutil traffic sent/received routed states. */
        received_bg_routed_state = 
				oms_bgutil_demand_received_stat_routed_state_get (OPC_FALSE);
        sent_bg_routed_state = 
				oms_bgutil_demand_sent_stat_routed_state_get (OPC_FALSE);

		/* Loop through the demand list and update demand throughput stats. */
		for (i = 0; i < num_demands; i++)
			{
			/* Remove the demand conversation info from the list. */
		    conversation_ptr = (OmsT_Basetraf_Conversation_Info *) 
				op_prg_list_remove (&demand_list, OPC_LISTPOS_HEAD);
		
			/* Cache the stat_info_ptr. */
			stat_info_ptr = conversation_ptr->stat_info_ptr;

			/* Update the demand traffic sent/received stats. */
			if (stat_info_ptr != OPC_NIL)
				{
				oms_bgutil_stats_update_for_flow (
					conversation_ptr->demand_objid, 
					&stat_info_ptr->last_sent_stat_update_time,	
					sent_bg_routed_state, OPC_NIL, &stat_info_ptr->traff_sent_pps_hndl, 
					OPC_NIL,  &stat_info_ptr->traff_sent_bps_hndl);

				oms_bgutil_stats_update_for_flow (
					conversation_ptr->demand_objid, 
					&stat_info_ptr->last_received_stat_update_time,	
					received_bg_routed_state, OPC_NIL, &stat_info_ptr->traff_receiv_pps_hndl, 
					OPC_NIL,  &stat_info_ptr->traff_receiv_bps_hndl);
				}
			}
		}
	else
		{
		/* Insert the conversation pointer into the demand list. */
		op_prg_list_insert (&demand_list, state_ptr, OPC_LISTPOS_TAIL);
		}
		
	FOUT;
	}

/** Null alloc and dealloc procedures when passing structure **/
/** data types in packets.                                   **/
OMSC_EXPORT void*
oms_basetraf_support_null_copy_proc (void* data_ptr)
    {
    /** Simply return the value that was passed in.         **/
    FIN (oms_basetraf_support_null_copy_proc (data_ptr));
	
    FRET (data_ptr);
    }
 
OMSC_EXPORT void
oms_basetraf_support_null_dealloc_proc (void * PRG_ARG_UNUSED(data_ptr))
    {
    /** DO nothing                                      **/
    FIN (oms_basetraf_support_null_dealloc_proc (data_ptr));
 
    FOUT;
    }

OMSC_EXPORT OmsT_Bgutil_Tracer_Packet_Info*
oms_basetraf_support_tracer_pk_mem_alloc (void) 
	{
	OmsT_Bgutil_Tracer_Packet_Info*  tracer_pk_info_ptr = OPC_NIL;
	static Pmohandle			     tracer_pk_pmh = OPC_PMO_INVALID;
	
	/** This function creates a memory pool for the tracer **/
	/** packet info struct (if it does not already exist)  **/
	/** and allocates memory from this pool.               **/
    FIN (oms_basetraf_support_tracer_pk_mem_alloc (void)) 
	
	if (tracer_pk_pmh == OPC_PMO_INVALID)
		{
		/* Define pool memory for the tracer packet info struct. */
		tracer_pk_pmh = op_prg_pmo_define ("Tracer Packet Info", 
			sizeof (OmsT_Bgutil_Tracer_Packet_Info), 100);

		if (tracer_pk_pmh == OPC_PMO_INVALID)
			op_sim_end ("OMS_BASETRAF", 
				"Unable to define pool memory for tracer packet info", "", "");
		
		/* Set the packet field print procedure for the 'fields'.	*/
		op_pk_format_print_proc_set ("bgutil_tracer", "trac_pkt_info_ptr", 
			oms_basetraf_support_tracer_pk_print_proc);
		}
	
	/* Allocate memory for the tracer packet info struct.*/
    tracer_pk_info_ptr = (OmsT_Bgutil_Tracer_Packet_Info *)	op_prg_pmo_alloc (tracer_pk_pmh);
	if (tracer_pk_info_ptr == OPC_NIL)
		op_sim_end ("OMS_BASETRAF", 
			"Unable to allocate memory for tracer packet info", "", "");
	
	/* Initialize all fields of this structure. */
	tracer_pk_info_ptr->src_objid					= OPC_OBJID_NULL;
	tracer_pk_info_ptr->dest_objid					= OPC_OBJID_NULL;
	tracer_pk_info_ptr->vc_objid					= OPC_OBJID_INVALID;
	tracer_pk_info_ptr->hold_time					= 0.0;
	tracer_pk_info_ptr->generation_idx				= 0;
	tracer_pk_info_ptr->bandwidth					= 0.0 ;
	tracer_pk_info_ptr->packets_per_sec				= 0.0;
	tracer_pk_info_ptr->pk_size_std_dev				= 0.0;
	tracer_pk_info_ptr->ete_delay_stathandle_ptr	= OPC_NIL;
	tracer_pk_info_ptr->pk_size_pdf					= OmsC_Bgutil_Unknown;
	tracer_pk_info_ptr->ia_time_pdf					= OmsC_Bgutil_Unknown;
	tracer_pk_info_ptr->pk_size_var					= 0.0;
	tracer_pk_info_ptr->ia_time_var					= 0.0;
	tracer_pk_info_ptr->start_overhead_at_layer     = -1;
	tracer_pk_info_ptr->model_atm_overhead          = OPC_TRUE;
	op_prg_list_init (&tracer_pk_info_ptr->segmentation_data_list);
    tracer_pk_info_ptr->conversation_info			= OPC_NIL;
	
    FRET (tracer_pk_info_ptr);
    }

void
oms_basetraf_support_tracer_pk_print_proc (void* generic_trc_pkt_info_ptr,
	Prg_List* output_lptr)
	{
	char		temp_str [256];
	char        pdf_name_str [32];
	OmsT_Bgutil_Tracer_Packet_Info* trc_pkt_info_ptr = OPC_NIL; 
	
	/** Called as part of a packet print, this procedure will	**/
	/** place the contents of the "fields" structure into a		**/
	/** printed list.											**/
	FIN (oms_basetraf_support_tracer_pk_print_proc (trc_pkt_info_ptr, output_lptr));
	
	trc_pkt_info_ptr = (OmsT_Bgutil_Tracer_Packet_Info*) generic_trc_pkt_info_ptr;
	
	sprintf(temp_str, "      source_objid      int         %-16d", trc_pkt_info_ptr->src_objid);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)

	sprintf(temp_str, "      dest_objid        int         %-16d", trc_pkt_info_ptr->dest_objid);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)
		
	sprintf(temp_str, "      flow ID           double         %-16f", trc_pkt_info_ptr->flow_id);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)
		
	sprintf(temp_str, "      hold_time         double      %-16.6f", trc_pkt_info_ptr->hold_time);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)

	sprintf(temp_str, "      generation_index  double      %-16.6f", trc_pkt_info_ptr->generation_idx);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)

	sprintf(temp_str, "      bits_per_sec      double      %-16.6f", trc_pkt_info_ptr->bandwidth);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)	
    
	sprintf(temp_str, "      packets_per_sec   double      %-16.6f", trc_pkt_info_ptr->packets_per_sec);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)	

	oms_basetraf_support_bgutil_pdf_name_get (trc_pkt_info_ptr->pk_size_pdf, pdf_name_str);
	sprintf(temp_str, "      pk_size_PDF       Bgutil_Pdf  %s", pdf_name_str);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)
		
	sprintf(temp_str, "      pk_size_var       double      %-16.6f", trc_pkt_info_ptr->pk_size_var);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)	
	
	oms_basetraf_support_bgutil_pdf_name_get (trc_pkt_info_ptr->ia_time_pdf, pdf_name_str);
	sprintf(temp_str, "      pk_ia_time_PDF    Bgutil_Pdf  %s", pdf_name_str);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)	
	
	sprintf(temp_str, "      pk_ia_time_var    double      %-16.6f", trc_pkt_info_ptr->ia_time_var);
	PKPRINT_STRING_INSERT (temp_str, output_lptr)	
		
	FOUT;
	}

OMSC_EXPORT void*
oms_basetraf_support_tracer_pk_copy_proc (void * data_ptr) 		
	{
	OmsT_Bgutil_Tracer_Packet_Info*  original_info_ptr = OPC_NIL;
	OmsT_Bgutil_Tracer_Packet_Info*  new_info_ptr = OPC_NIL;
	
	/** This function creates a new copy of the tracer		**/ 
	/** packet info structure.								**/
    FIN (oms_basetraf_support_tracer_pk_copy_proc (data_ptr)) 
	
    /* Typecast the pointer to the original struct. */		
	original_info_ptr = (OmsT_Bgutil_Tracer_Packet_Info*) data_ptr; 
	
	/* Allocate memory for the new copy of the struct. */
	new_info_ptr = oms_basetraf_support_tracer_pk_mem_alloc ();		

	/* Create a new copy of the original struct. */  
	op_prg_mem_copy (original_info_ptr, new_info_ptr, 
		sizeof(OmsT_Bgutil_Tracer_Packet_Info));
	
	/* Copy the segmentation info list, if it is non-nil. 	*/
	if (op_prg_list_size (&original_info_ptr->segmentation_data_list) > 0)
		{
		op_prg_list_init (&new_info_ptr->segmentation_data_list);

		oms_basetraf_segm_list_elems_copy (&original_info_ptr->segmentation_data_list, 
			&new_info_ptr->segmentation_data_list);
		}
   
    FRET (new_info_ptr);
    }


OMSC_EXPORT void
oms_basetraf_support_tracer_pk_dealloc_proc (void * data_ptr) 		
	{
    OmsT_Bgutil_Tracer_Packet_Info*  tracer_pk_info_ptr = OPC_NIL;
	
	/** This function deallocates the memory used by the   	**/
	/** tracer packet info structure.						**/
    FIN (oms_basetraf_support_tracer_pk_dealloc_proc (data_ptr)) 
		
	/* Typecast the data_ptr into a tracer packet info ptr	*/
	tracer_pk_info_ptr = (OmsT_Bgutil_Tracer_Packet_Info*) data_ptr; 	

	/* Deallocate the elements of the segmentation info		*/
	/* list. 												*/
	oms_basetraf_segm_list_elems_free (&tracer_pk_info_ptr->segmentation_data_list);

	/* Free the tracer packet information.					*/
	op_prg_mem_free (tracer_pk_info_ptr);
	
    FOUT;
    }


OMSC_EXPORT OmsT_Tracer_Segm_Info*
oms_basetraf_segm_info_mem_alloc (void) 
	{
	OmsT_Tracer_Segm_Info*      segm_info_ptr = OPC_NIL;
	static Pmohandle			segm_info_pmh = OPC_PMO_INVALID;
	 
	/** This function creates a memory pool for the bgutil **/
	/** segmentation info struct (if it does not already   **/
	/** exist) and allocates memory from this pool.        **/
    FIN (oms_basetraf_segm_info_mem_alloc (void)) 
	
	if (segm_info_pmh == OPC_PMO_INVALID)
		{
		/* Define pool memory for the segmentation info struct. */
		segm_info_pmh = op_prg_pmo_define ("Bgutil Segmentation Info", 
			sizeof (OmsT_Tracer_Segm_Info), 100);

		if (segm_info_pmh == OPC_PMO_INVALID)
			op_sim_end ("OMS_BASETRAF", 
				"Unable to define pool memory for bgutil segmentation info", "", "");
		}
	
	/* Allocate memory for the segmentation info struct.*/
    segm_info_ptr = (OmsT_Tracer_Segm_Info *) op_prg_pmo_alloc (segm_info_pmh);
	if (segm_info_ptr == OPC_NIL)
		op_sim_end ("OMS_BASETRAF", 
			"Unable to allocate memory for bgutil segmentation info", "", "");
	
	/* Initialize the fields of this structure. */
	segm_info_ptr->pk_size_pdf = OmsC_Bgutil_Constant;
	segm_info_ptr->bits_multiplier = 1.0;
	segm_info_ptr->packets_multiplier = 1.0;
	
	
    FRET (segm_info_ptr);
    }

OMSC_EXPORT void
oms_basetraf_segm_info_dealloc (void * info_ptr)		
	{
    OmsT_Tracer_Segm_Info*  segm_info_ptr;
	
	/** This function deallocates the memory used by **/
	/** the bgutil segmentation info struct.         **/
    FIN (oms_basetraf_segm_info_dealloc (info_ptr)) 
		
	/* Typecast the data_ptr into a segmentation info ptr. */
	segm_info_ptr = (OmsT_Tracer_Segm_Info*) info_ptr; 	

	/* Deallocate memory used by the segmentation info ptr. */		
	op_prg_mem_free (segm_info_ptr);
	
    FOUT;
    }


OMSC_EXPORT void*
oms_basetraf_segm_list_elems_copy (List * original_list_ptr, List * new_list_ptr)		
	{
	OmsT_Tracer_Segm_Info*  orig_segm_info_ptr;  
	OmsT_Tracer_Segm_Info*  new_segm_info_ptr;
	int                     list_index;  
	
	/** This function creates a new copy of the bgutil segmentation info list. **/ 
    FIN (oms_basetraf_segm_list_copy_proc (original_list_ptr, new_list_ptr)) 
	
    /* Get the original segmentation info list size. */
	list_index = op_prg_list_size (original_list_ptr);		
		
	/* Create a new copy of the original segmentation list. */
	while (list_index > 0)
		{
		/* Get the next list element from the original list. */
		orig_segm_info_ptr = (OmsT_Tracer_Segm_Info*) op_prg_list_access 
				(original_list_ptr, (list_index - 1));
		
		/* Allocate memory for the new list element. */
		new_segm_info_ptr = oms_basetraf_segm_info_mem_alloc ();
		
		/* Copy the struct members. */
		new_segm_info_ptr->layer_type         = orig_segm_info_ptr->layer_type;
	    new_segm_info_ptr->pk_size_pdf        = orig_segm_info_ptr->pk_size_pdf;
	    new_segm_info_ptr->bits_multiplier    = orig_segm_info_ptr->bits_multiplier;
	    new_segm_info_ptr->packets_multiplier = orig_segm_info_ptr->packets_multiplier;

		/* Insert the copied element at the head of the new list. */
		op_prg_list_insert (new_list_ptr, new_segm_info_ptr, OPC_LISTPOS_HEAD);
		
		/* Decrement the list index. */
		list_index--;
		}
	
    FRET (new_list_ptr);
    }

OMSC_EXPORT void
oms_basetraf_segm_list_elems_free (List * list_ptr)		
	{
	int                     list_index;  
	
	/** This procedure deallocates memory used by the  **/
	/** elements of the bgutil segmentation info list. **/ 
    FIN (oms_basetraf_segm_list_elems_free (list_ptr)) 
	
    /* Get the segmentation info list size. */
	list_index = op_prg_list_size (list_ptr);		
   
	/* Clear the list. */
	while (list_index > 0)
		{
		/* Deallocate memory used by the element. */
		oms_basetraf_segm_info_dealloc (op_prg_list_remove (list_ptr, OPC_LISTPOS_TAIL));
	
		list_index--;
		}
	
    FOUT;
    }

OMSC_EXPORT void
oms_basetraf_support_bgutil_pdf_name_get (OmsT_Bgutil_Pdf bgutil_pdf, char* str_ptr) 		
	{
	/** Called as part of a bgutil_tracer packet print, this procedure **/
	/** will copy the appropriate OmsT_Bgutil_Pdf distribution name    **/
	/** into the string pointer passed in as the second argument.      **/ 
    FIN (oms_basetraf_support_bgutil_pdf_name_get (bgutil_pdf, str_ptr)) 
	
	switch (bgutil_pdf)
			{
			case OmsC_Bgutil_Constant:
				{
				strcpy (str_ptr, "constant");
				break;
				}
			case OmsC_Bgutil_Exponential:
				{
				strcpy (str_ptr, "exponential");
				break;
				}
			case OmsC_Bgutil_Pareto:
				{
				strcpy (str_ptr, "pareto");
				break;
				}
			case OmsC_Bgutil_Uniform:
				{
				strcpy (str_ptr, "uniform");
				break;
				}
			case OmsC_Bgutil_Normal:
				{
				strcpy (str_ptr, "normal");
				break;
				}	
			case OmsC_Bgutil_Unknown:
				{
				strcpy (str_ptr, "unknown");
				break;
				}		
			default:
				{
				strcpy (str_ptr, "undefined");
				break;
				}	
		    }
    FOUT;
	}

OMSC_EXPORT void
oms_basetraf_bgutil_pdf_details_parse (char* pdf_details_str,
	OmsT_Bgutil_Pdf* pdf_enum_ptr, double* variance_ptr)
	{
	List*	pdf_args_lptr;
	char	pdf_name [256];

	/** This function parses the details of modeling the variability in	**/
	/** bgutil packet sizes or interarrival times. While doing that it	**/
	/** uses the PDF information in determining which further			**/
	/** information is necessary for the requested variability type.	**/
	FIN (oms_basetraf_bgutil_pdf_details_parse (<args>));

	/* First decompose the string containing PDF name and its arguments.*/
	pdf_args_lptr = op_prg_str_decomp (pdf_details_str, "(,)");
	
	/* Obtain the name of the distribution, which should be at the top	*/
	/* of the list.														*/
	strcpy (pdf_name, (char *) op_prg_list_access (pdf_args_lptr, 0));

	/* Trim the space character at the end.								*/
	pdf_name [strlen (pdf_name) - 1] = '\0';

	/* Also store the packet size PDF as an enumarated type for			*/
	/* quicker comparison.												*/
	*pdf_enum_ptr = oms_basetraf_bgutil_pdf_from_name (pdf_name);
	
	/* Initialize the parameter fields of the bgutil info data			*/
	/* structure.														*/
	*variance_ptr = -1.0;

	/* Update these fields based on the distribution.					*/
	switch (*pdf_enum_ptr)
		{
         case OmsC_Bgutil_Constant:
			{
			/* For constant PDF, the variance over	*/
			/* mean ratio are always zero.			*/
			*variance_ptr = 0.0;
			break;
			}

		case OmsC_Bgutil_Exponential:
			{
			/* For exponential distribution, variance */
			/* is equal to square of the mean.		  */

			break;
			}

		case OmsC_Bgutil_Normal:
		case OmsC_Bgutil_Pareto:		
			{
			/* For normal distribution, variance value is		*/
			/* provided by the user and stored as the third 	*/
			/* element in the decomposition list.				*/
			/* Similarly, for Pareto, shape value is specified	*/
			/* by the user. Location will be calculated.		*/
			*variance_ptr = atof ((char *) op_prg_list_access (pdf_args_lptr, 2));
			break;
			}

		case OmsC_Bgutil_Uniform:
		
			{
			/* For uniform distribution, the min value is specified by	*/
			/* the user. Max value is obtained from traffic browser.	*/
			/* The minimum value is stored as second element in the		*/
			/* decomposition list.										*/
			*variance_ptr = atof ((char *) op_prg_list_access (pdf_args_lptr, 1));

			break;
			}
			
		case OmsC_Bgutil_Unknown:
			{
			/* Unknown distribution. Disable the variability using		*/
			/* constant packet size.									*/
			*variance_ptr = 0.0;
			break;
			}
			
		default:
			{
			break;
			}
		}

	/* Clean up the decomposition list to prepare it for parsing the	*/
	/* the interarrival variability information.						*/
	op_prg_list_free (pdf_args_lptr);
	op_prg_mem_free (pdf_args_lptr);
	
	FOUT;
	}

static OmsT_Bgutil_Pdf
oms_basetraf_bgutil_pdf_from_name (const char* pdf_name)
	{

	/** This fucntion coverts the given PDF name into an enumerated		**/
	/** type value, which is used in the rest of computations for		**/
	/** efficiency purposes.											**/
	FIN (oms_basetraf_bgutil_pdf_from_name (pdf_name));

	/* Use string comparison to determine the PDF index of given PDF 	*/
	/* name. As a heuristic approach, start with most commonly used		*/
	/* PDFs.															*/
	if (strcmp (pdf_name, "exponential") == 0)
		{
		FRET (OmsC_Bgutil_Exponential);
		}
	else if (strcmp (pdf_name, "pareto") == 0)
		{
		FRET (OmsC_Bgutil_Pareto);
		}
	else if (strcmp (pdf_name, "normal") == 0)
		{
		FRET (OmsC_Bgutil_Normal);
		}
	else if (strcmp (pdf_name, "uniform") == 0)
		{
		FRET (OmsC_Bgutil_Uniform);
		}
	else if (strcmp (pdf_name, "constant") == 0)
		{
		FRET (OmsC_Bgutil_Constant);
		}

	/* If no match is found, return unknown PDF.						*/	
	FRET (OmsC_Bgutil_Unknown);
	}

	
OMSC_EXPORT void 
oms_profile_generate_events (PrgT_Profile_Handle pps_hndl, PrgT_Profile_Handle bps_hndl,
	double start_time, double duration, double delta_t_to_endsim, double growth_factor, int* num_intervals, 
	OmsT_Basetraf_Event** event_list, double* std_dev, int demand_index, double sim_duration, 
	Boolean trace_active, Cmohandle cmo_h, Objid dest_objid, double pk_size_for_pps_profile)
	{
	PrgT_Profile_Data_Entry* pps_values;
	PrgT_Profile_Data_Entry* bps_values;
	PrgT_Date    start_date = PRGC_DATE_VALUE_UNDEFINED;
	PrgT_Date    profile_start_date = PRGC_DATE_VALUE_UNDEFINED;
	unsigned int num_pps_entries;
	unsigned int num_bps_entries;
	unsigned int num_events; 
	unsigned int i_pps; 
	unsigned int i_bps;
	unsigned int mid_index; 
	unsigned int max_pps_index; 
	unsigned int max_bps_index; 
	List raw_event_list; int length; 
	OmsT_Basetraf_Event* raw_event_ptr; 
	OmsT_Basetraf_Event* zero_event_ptr;
	
	int	i;
	int non_zero_intv_cnt; 
	double pk_size_accum; 
	double pk_size_sq_accum;
	double per_intv_mean_pk_size; 
	double per_dmnd_mean_pk_size; 
	double time_limit;

	double total_bits = 0.0;
	double total_packets = 0.0;
	double time_averaged_pk_size = 8.0 * 237.0;

	char msg0[512];
	char msg1[512];

	static Boolean              network_base_time_obtained = OPC_FALSE;
	static PrgT_Date            network_base_time =  PRGC_DATE_VALUE_UNDEFINED; 
	double						previous_bps_value = 0, previous_pps_value = 0;
	static Boolean				first_time = OPC_TRUE;
	static Boolean					undefined_behavior = TREAT_AS_ZERO;
	
	/* This function generates all the events associated with the traffic */
	/* level changes in the bps/pps profile of a demand (of demand_objid).*/
	/* An event (OmsT_Basetraf_Event) refers to a change in the bps/pps   */
	/* level of a flow. This function gathers all the events from one demand, */
	/* for the benefit of the agenda, which is a collection of such events */
	/* from all demands. */
		
	FIN (oms_profile_generate_events(pps_hndl, bps_hndl, ...));

	/* Read the simulation attribute that will tell us how undefined values are to be interpreted.	*/
	if (first_time)
		{
		prg_env_attr_value_get (PrgC_Env_Attr_Boolean, "traffic_profile_undef_value_treat_as_zero", &undefined_behavior);
		first_time = OPC_FALSE;
		}
	
	*event_list = OPC_NIL;
	*num_intervals = 0; 

	/* bps information is always required */
	if (bps_hndl == PRGC_NIL_PROFILE_HANDLE)
		{
		FOUT; 
		}

	if ((pk_size_for_pps_profile < 0.0) && (pps_hndl == PRGC_NIL_PROFILE_HANDLE))
		{
		/* A negative value means the packet size should come  */
		/* from the pps profile but the profile handle is NIL. */ 
   		   FOUT; 
		}
	
    /* Obtain the network base time. */
	if (network_base_time_obtained == OPC_FALSE)
		{
	    network_base_time = op_sim_base_time_get ();
	
        if (network_base_time < 0.0)
			network_base_time = PRGC_DATE_VALUE_UNDEFINED;
	
		/* Do it only once. */
		network_base_time_obtained = OPC_TRUE;
		}

	/* Get the bps profile start date. */ 
    profile_start_date = prg_profile_start_time_get (bps_hndl); 
	
    if ((network_base_time  != PRGC_DATE_VALUE_UNDEFINED) && 
		(profile_start_date != PRGC_DATE_VALUE_UNDEFINED))
		{
		/* Both profile start time and network base time */
		/* time are defined using calendar time values.  */ 
		
		/* Calculate the profile start date taking into account the  */
		/* offset caused by the background traffic start delay value.*/
		prg_date_offset_add (network_base_time, start_time, &start_date);
		}

	bps_values = prg_profile_all_data_entries_get_bt (bps_hndl, start_date, 
		PRGC_PROFILE_DATA_OPT_INCLUDE_INITIAL | PRGC_PROFILE_DATA_OPT_INCLUDE_UNDEFINED, &num_bps_entries);

	/* There must be at least one bps point in the profile */
	if (num_bps_entries < 1)
		FOUT;
	
	if (pk_size_for_pps_profile > 0.0)
		{
		/* In this case, traffic must have a known packet size. Use    */
		/* the average packet size passed in in the function argument. */ 
		
		/* Create an artificial pps_values array to reflect */
	   	/* the average packet size.                         */
		pps_values = (PrgT_Profile_Data_Entry*) op_prg_mem_alloc (num_bps_entries * 
			sizeof (PrgT_Profile_Data_Entry)); 
		num_pps_entries = num_bps_entries; 
		
		for (i_pps = 0; i_pps < num_pps_entries; i_pps ++)
			{
			pps_values [i_pps].x = bps_values [i_pps].x; 
			pps_values [i_pps].y = bps_values [i_pps].y /pk_size_for_pps_profile;
			}
		}
	else
		{
        /* The packet size should be calculated from the pps profile. */
		
		/* Get the profile start date. */ 
        profile_start_date = prg_profile_start_time_get (pps_hndl); 
		
		if (profile_start_date == PRGC_DATE_VALUE_UNDEFINED)
			{
			/* Reset the start date if the pps profile does */
			/* not use calendar time.                       */ 
			start_date = PRGC_DATE_VALUE_UNDEFINED;
			}

		/* Read the pps values from the profile */ 
       	pps_values = prg_profile_all_data_entries_get_bt (pps_hndl, start_date,
			PRGC_PROFILE_DATA_OPT_INCLUDE_INITIAL | PRGC_PROFILE_DATA_OPT_INCLUDE_UNDEFINED, &num_pps_entries);
		}
	
	/* For memory allocation purposes, determine how many events can be             */
	/* accomodated within the interval (start_time, start_time + duration)          */
	/* intersected with the interval (start_time, start_time + delta_t_to_endsim). */    
	time_limit = (duration < delta_t_to_endsim)? duration: delta_t_to_endsim;
	
	/* Take a union over the pps and bps intervals.             */
	/* Collapse contiguous zero event into extended zero events.*/
	
	/* There must be at least one pps point in the profile */
	if (num_pps_entries < 1)
		FOUT; 
	
	/* Eliminate pps entries beyond the bgutil duration.   */
	/* max_pps should point to the maximum index for which */
	/* the pps_values[] is less than time_limit.           */
	max_pps_index = num_pps_entries - 1;
	i_pps = 0; 
	while ((i_pps <= max_pps_index) && (max_pps_index >1))
		{
		mid_index = (max_pps_index + i_pps)/2;
		if (pps_values[mid_index].x < time_limit)
			{
			i_pps = mid_index +1; 
			}
		else if (pps_values[mid_index].x > time_limit)
			{
			max_pps_index = mid_index -1; 
			}
		else if (pps_values[mid_index].x == time_limit)
			{
			max_pps_index = mid_index -1; 
			}
		}
	
	if (max_pps_index <= 1)
		{
		if ((max_pps_index == 1) && (pps_values[1].x >= time_limit))
				max_pps_index--; 
					
		if ((max_pps_index == 0) && (pps_values[0].x >= time_limit))
			{
			/* no points found in the pps profile */
			FOUT; 
			}		
		}
	
	max_bps_index = num_bps_entries -1; 
	/* Eliminate bps entries beyond the bgutil duration.   */
	/* max_bps should point to the maximum index for which */
	/* the bps_values[] is less than time_limit.           */
	max_bps_index = num_bps_entries - 1;
	i_bps = 0;
	while ((i_bps <= max_bps_index) && (max_bps_index > 1))
		{
		mid_index = (max_bps_index + i_bps)/2; 
		if (bps_values[mid_index].x < time_limit)
			{
			i_bps = mid_index +1; 
			}
		else if (bps_values[mid_index].x > time_limit)
			{
			max_bps_index = mid_index -1; 
			}
		else if (bps_values[mid_index].x == time_limit)
			{
			max_bps_index = mid_index -1; 
			}
		}
	
	if (max_bps_index <= 1)
		{
		if ((max_bps_index == 1)&&(bps_values[1].x >= time_limit))
				max_bps_index--; 		
		if ((max_bps_index == 0) && (bps_values[0].x >= time_limit))
			{
			/* no points found in the bps profile */
			FOUT; 
			}		
		}


    /* Write a simulation log if the hybrid */
	/* simulation efficiency mode is used.  */
	oms_bgutil_nl_hybrid_efficiency_used ();
	
    op_prg_list_init(&raw_event_list); 
	i_pps = 0; i_bps = 0; 
	
	/* Make a list of events that arise from the bps and pps profiles. */
	/* This list will incur post-processing to collapses several conti-*/
	/* guous zero events into one. */
	while ((i_pps <= max_pps_index)&&(i_bps <= max_bps_index))
		{
		raw_event_ptr = (OmsT_Basetraf_Event*) op_prg_mem_alloc(sizeof(OmsT_Basetraf_Event));
		
		/* Set the beginning of the event at the most */
		/* advanced x-coordinate (time) among the two */
		/* (bps and pps) current profile points.      */
 		raw_event_ptr->start_time = (pps_values[i_pps].x >= 
			bps_values[i_bps].x ) ? pps_values[i_pps].x : bps_values[i_bps].x; 
		
		raw_event_ptr->bits_per_sec = bps_values[i_bps].y; 
		raw_event_ptr->packets_per_sec = pps_values[i_pps].y; 		

		/* If either of them is undefined, then set the value to zero or previous value,	*/
		/* based on user preference.														*/
		if (raw_event_ptr->bits_per_sec == PRGC_PROFILE_DATA_VALUE_UNDEFINED)
			raw_event_ptr->bits_per_sec = (undefined_behavior == TREAT_AS_ZERO) ? 0 : previous_bps_value;

		if (raw_event_ptr->packets_per_sec == PRGC_PROFILE_DATA_VALUE_UNDEFINED) 
			raw_event_ptr->packets_per_sec = (undefined_behavior == TREAT_AS_ZERO) ? 0 : previous_pps_value;

		previous_bps_value = raw_event_ptr->bits_per_sec;
		previous_pps_value = raw_event_ptr->packets_per_sec;

		/* Set the end of this event at the least */
		/* advanced x-coordinate (time) among the */
		/* two (bps/pps) current profile points.  */
		if ((i_pps == max_pps_index) && (i_bps == max_bps_index))
			{
			/* This is the last event. However, we will not simply   */
			/* set its end_time to coincide with time_limit.         */
			/* In case time_limit is determined by end sim and not   */
			/* by the end of the bgutil window on this demand,       */
			/* setting the end of this event to time_limit, will make*/
			/* it coincide with the end sim - with the side effect of*/
			/* making the tracer frequency of this last event dependent*/
			/* on endsim. We will eliminate this dependency, since we  */
			/* do NOT want the user to shorten the simulation time and */
			/* to realize that the behavior before endsim has changed. */
			if (time_limit == delta_t_to_endsim)
				{ 
				/* set the end of this last event to the nearest */ 
				/* profile point beyond endsim, if any.          */
				if (max_pps_index >= num_pps_entries-1)
					{
					if (max_bps_index >= num_bps_entries -1)
						{/* no profile points left */
					    raw_event_ptr->end_time = duration;
						}
					else
						{
						/* bps profile point left */
						raw_event_ptr->end_time = bps_values[max_bps_index +1].x;
						}
					}
				else
					{
					if (max_bps_index >= num_pps_entries -1)
						{ /* pps profile points left */
						raw_event_ptr->end_time = pps_values[max_pps_index +1].x; 
						}
					else
						{ /* both pps and bps profile points left */
						  /* pick the minimum among them.         */	
						raw_event_ptr->end_time = (pps_values[max_pps_index +1].x < 
							bps_values[max_bps_index +1].x)? 
							pps_values[max_pps_index +1].x: bps_values[max_bps_index +1].x;  
						}
					}
				}
			else
				{
				/* time_limit is determined by the end of the bgutil time  */
				/* window on this demand. Set the event to time_limit.     */
				raw_event_ptr->end_time = time_limit; 					
				}
			
			i_pps++; /* loop will end as index just advanced beyond bounds */ 
			}
		else if ((i_pps < max_pps_index)&&(i_bps < max_bps_index))
			{
			/* profile points left to process in both pps and bps arrays */
			if (pps_values[i_pps+1].x == bps_values[i_bps+1].x)
				{
				/* if bps and pps points coincide at this */
				/* event's ending, advance both indices.  */
				raw_event_ptr->end_time = pps_values[i_pps+1].x;
				i_pps++; i_bps++; 
				}
			else if (pps_values[i_pps+1].x < bps_values[i_bps+1].x)
				{
				/* advance pps index */
				raw_event_ptr->end_time = pps_values[i_pps+1].x; 
				i_pps++; 
				}
			else 
				{
				/* advance bps index */
				/* (pps_values[i_pps+1].x > bps_values[i_bps+1].x */
				raw_event_ptr->end_time = bps_values[i_bps+1].x;
				i_bps++; 
				}
			}
		else if (i_pps< max_pps_index)
			{
			/* no points left in the bps profile */
			/* continue with the pps points.     */
			raw_event_ptr->end_time = pps_values[i_pps+1].x;
			i_pps++; 
			}
		else
			{
			/* no points left in the pps profile */
			/* continue with the bps points.     */
			raw_event_ptr->end_time = bps_values[i_bps+1].x; 
			i_bps++; 
			}
	

        if (pk_size_for_pps_profile == OMSC_BASETRAF_PK_SIZE_TIME_AVERAGE)
			{
            /* Count the total_bits and total_packets so that we can */
			/* later calculate the time averaged packet size.        */   
			
		    double event_duration = raw_event_ptr->end_time - raw_event_ptr->start_time;

			if (event_duration > 0.0)
				{
				total_bits += raw_event_ptr->bits_per_sec * event_duration;
				total_packets += raw_event_ptr->packets_per_sec * event_duration;
				}
			}
		
		/* finished constructing another event -  */
		/* insert it in our provisional event list.*/
		op_prg_list_insert(&raw_event_list, raw_event_ptr, OPC_LISTPOS_TAIL); 
		}

	
	if (pk_size_for_pps_profile == OMSC_BASETRAF_PK_SIZE_TIME_AVERAGE)
		{
        /* The time_average method is used, calculate the average pk size. */  
		
		if ((total_bits > 0.0) && (total_packets))
			{
			time_averaged_pk_size = total_bits/total_packets; 
			}

		//Sanity check
		if (time_averaged_pk_size < 8.0)
			{
			time_averaged_pk_size = 8.0;
			}
		}

    
	/* In the following we are going to make sure that for multicast demands	*/
	/* we will send 2 tracer packets of 0 byte size before the actual 			*/
	/* background traffic  profile starts. This is to make presentation of		*/
	/* throughput statistics look more intuitive for a case when multicast 		*/
	/* switches to SPT after the first packet for the destination has been		*/
	/* received (default settings).												*/
	/* This will be done by creating a new event to send 0 byte packets and		*/
	/* inserting this event in the agenda. We will also shift the start time of	*/
	/* traffic by 1 second.	The extra tracer packets will have 0 size			*/ 
	if (dest_objid == OMSC_BASETRAF_MCAST_DEST_OBJID)
		{
		OmsT_Basetraf_Event*   new_event_ptr;
		OmsT_Basetraf_Event*   first_event_ptr;
		
		/* Allocate memory for the new event.				*/
		new_event_ptr = (OmsT_Basetraf_Event*) op_prg_mem_alloc (sizeof(OmsT_Basetraf_Event));
		
		/* Access the first event.	*/
		first_event_ptr = (OmsT_Basetraf_Event*) op_prg_list_access (&raw_event_list, OPC_LISTPOS_HEAD);
		
		new_event_ptr->start_time 	= first_event_ptr->start_time;
		new_event_ptr->end_time		= first_event_ptr->start_time + 1;
		
		first_event_ptr->start_time 	= new_event_ptr->end_time;
		
		new_event_ptr->bits_per_sec 	= 0;
		new_event_ptr->packets_per_sec 	= 2; 
		
		op_prg_list_insert(&raw_event_list, new_event_ptr, OPC_LISTPOS_HEAD); 
		
		max_pps_index++;
		max_bps_index++;
		}

	/* The last event in the raw event list is possibly straddling */
	/* endsim. This situation is a consequence of our wanting to   */
	/* make the tracer frequency independent of the point in time  */
	/* when endsim occurs. However, if the last event is a zero    */
	/* event, and in addition, if this last event is the first zero*/
	/* event in a series of contiguous zero events, then we will   */
	/* not guarantee that the tracer density in time across this   */
	/* last zero will not be affected by the timing of endsim.     */
	
	length = op_prg_list_size(&raw_event_list);
	raw_event_ptr = (OmsT_Basetraf_Event*) op_prg_list_access(&raw_event_list, length -1);
	if ((raw_event_ptr->bits_per_sec == 0.0) || 
		(raw_event_ptr->packets_per_sec == 0.0))
		{
		i_pps = max_pps_index; i_bps = max_bps_index; 
		
		/* advance pps index in pursuit of zero event series */
		while ((i_pps <= num_pps_entries-1) && (pps_values[i_pps].y == 0.0))
			i_pps++; 
		
		/* advance bps index in pursuit of zero event_series */
		while ((i_bps <= num_bps_entries-1) && (bps_values[i_bps].y == 0.0))
			i_bps++; 
		
		if ((i_pps == num_pps_entries)||(i_bps = num_bps_entries))
			{ 
			/* The bps or pps profile has a contiguous zero event        */
			/* series lasting till the end of the bgutil on this demand. */
			raw_event_ptr->end_time = duration; 
			}
		else 
			{
			/* choose the farthest end of the zero event series */
			raw_event_ptr->end_time = (pps_values[i_pps].x > bps_values[i_bps].x)?
					pps_values[i_pps].x: bps_values[i_bps].x;
			}
		}
	
	
    /* Completed a provisional events list (raw_event_list). */
    /* We need to sweep the list once, collapsing all        */
    /* contiguous zero events into a single event.           */
    i = 0;
   	
	while (i < length)
        {
        /* Inspect the next event */
        raw_event_ptr = (OmsT_Basetraf_Event*) op_prg_list_access(&raw_event_list, i);

        if ((raw_event_ptr->bits_per_sec == 0.0) ||
            (raw_event_ptr->packets_per_sec == 0.0))
            {          
            /* This may be the beginning of an extended zero event.*/
            zero_event_ptr = raw_event_ptr;
            /* Make sure both bps and pps are set to 0 on the zero  */
            /* event - otherwise, only one of the 2 rates may be 0. */
            zero_event_ptr->bits_per_sec = 0.0;
            zero_event_ptr->packets_per_sec = 0.0;
           
            /* Make sure you are not on the last profile point already */
            if (i == length - 1)
                {
                /* force the index out of range, so that     */
                /* appropriate exit condition will be caught */
                i++;
                break;
                }

            /* If not on the last profile point, look at the following events, */
            /* pursuing an extended zero event, if one is found. */
            i++;
            raw_event_ptr = (OmsT_Basetraf_Event*) op_prg_list_access(&raw_event_list, i);
			/* As we seek the end of the (extended) zero event    */
			/* cache the most recent end_time for the zero event. */
			time_limit = raw_event_ptr->end_time; 
			
            while ((i< length)&&((raw_event_ptr->bits_per_sec == 0.0)||
                (raw_event_ptr->packets_per_sec == 0.0)))
                {
				/* Cache the most recent end time for the zero event.    */
				/* When we reached the end of this series of contiguous  */
				/* zero events, we need to set the end of the single zero*/
				/* event replacing the series to the last last end_time  */
				/* recorded for an event in the series. */
				time_limit = raw_event_ptr->end_time; 
				
                /* Remove all the ensuing contiguous zero events */
                op_prg_list_remove(&raw_event_list, i); length --;
                op_prg_mem_free(raw_event_ptr);

                /* the index i will point to the next event */
                /* after the removal of the current one.    */
                if (i < length)
                    {
                    raw_event_ptr = (OmsT_Basetraf_Event*) op_prg_list_access(&raw_event_list, i);
                    }
                else
                    {
                    break;
                    }  
                }

            if (i < length)
                {      
                zero_event_ptr->end_time = raw_event_ptr->start_time;
                }
            else
                {
                zero_event_ptr->end_time = time_limit;
                }
            }
        else
            { /* This is not a zero event. Advance. */
            i++;

            
			if ((pk_size_for_pps_profile == OMSC_BASETRAF_PK_SIZE_TIME_AVERAGE)) 
				{
                /* The time_average method is used. This is a good place to update */
				/* the packet size information without running an extra loop.      */
				
                raw_event_ptr->packets_per_sec = raw_event_ptr->bits_per_sec/time_averaged_pk_size;
				}
            }
        }

	
	/* The collapsing of contiguous zero events  */
	/* in the provisional event list is now done.*/

	/* Compute how many events are left. */
	num_events = op_prg_list_size(&raw_event_list); 	
   
	/* There will be num_events Basetraf_Events  */
 	/* plus one zero event after the bgutil      */
	/* traffic for this demand dies.             */
	/* Hence num_intv + 1 events to be allocated.*/
	
	/* Note: do not deallocate the event_list built */
	/* inside this function. The agenda will keep   */
	/* a list of pointers to these events.          */
	*event_list = (OmsT_Basetraf_Event*) prg_cmo_alloc 
		(cmo_h, (num_events + 1) * sizeof(OmsT_Basetraf_Event)); 

  	/* initialize vars needed to compute the */
	/* std dev of all non-zero mean pk sizes */
    /* associated with each interval.        */
	non_zero_intv_cnt = 0;
	pk_size_accum = 0.0 ; 
	pk_size_sq_accum = 0.0;
	per_intv_mean_pk_size = 0.0;
	
	/* Transfer events from the provisional list */
	/* onto the permanent list event_list.      */
	for (i = 0; i < num_events; i++)
		{
		raw_event_ptr = (OmsT_Basetraf_Event*) op_prg_list_remove(
			&raw_event_list, OPC_LISTPOS_HEAD);
		(*event_list)[i].start_time = start_time + raw_event_ptr->start_time; 
		(*event_list)[i].end_time = start_time + raw_event_ptr->end_time;
		(*event_list)[i].bits_per_sec = raw_event_ptr->bits_per_sec * growth_factor; 
		(*event_list)[i].packets_per_sec = raw_event_ptr->packets_per_sec * growth_factor;
		(*event_list)[i].conversation_index = demand_index; 
		
		/* update mean and std_dev of non-zero packet sizes */
		if (raw_event_ptr->bits_per_sec != 0.0)
			{
			per_intv_mean_pk_size = (*event_list)[i].bits_per_sec/
				(*event_list)[i].packets_per_sec; 
			pk_size_accum += per_intv_mean_pk_size; 
			pk_size_sq_accum += per_intv_mean_pk_size * per_intv_mean_pk_size;
			}
		
		op_prg_mem_free(raw_event_ptr); 
		}
	

	/* Compute the std dev of the mean packet sizes belonging to */
	/* the non-zero traffic intervals arising from this demand.  */
	per_dmnd_mean_pk_size = pk_size_accum/non_zero_intv_cnt; 
    if (non_zero_intv_cnt == 0 || non_zero_intv_cnt == 1)
		{
		/* Standard deviation should be zero. */
		*std_dev = 0.0; 
		}
	else
		{
		/* Calculate the standard deviation. */
		*std_dev = sqrt(pk_size_sq_accum/non_zero_intv_cnt - 
			per_dmnd_mean_pk_size * per_dmnd_mean_pk_size); 
		}
	
	if (trace_active == OPC_TRUE)
		{
		sprintf (msg0, "    pk_size_std_dev:           %20.10f",
					*std_dev);
		sprintf (msg1, "    conversation_pk_size_mean: %20.10f", per_dmnd_mean_pk_size);
				op_prg_odb_print_minor ("", msg0, msg1, OPC_NIL);
		}
	
	/* Insert a final event of zero bps/pps to span the interval */
	/* between the end of bgutil and the end of sim.             */
	/* Note that before coming in this func., we made sure that  */
	/* start_time + duration <= sim_duration.        			 */
	(*event_list)[num_events].start_time = start_time + duration; 
	(*event_list)[num_events].end_time = sim_duration; 
	(*event_list)[num_events].bits_per_sec = 0.0;
	(*event_list)[num_events].packets_per_sec = 0.0;
	(*event_list)[num_events].conversation_index = demand_index; 	

	/* There are num_events bgutil traffic intervals inside    */
	/* the time window (start_time, start_time + duration).    */
	/* Plus one more interval spanning the time window         */
	/* (start_time + duration, sim_duration).                  */
	/* Note that the number of bgutil traffic intervals        */
	/* coincides with the number of traffic events, since      */
	/* there is one event for the beginning of each interval.  */
	*num_intervals = num_events + 1;
 	
	op_prg_mem_free(pps_values); 
	op_prg_mem_free(bps_values);
	
	FOUT; 
	}
	
