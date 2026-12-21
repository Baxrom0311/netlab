/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_support_v2.ex.c (56200 bytes, 1770 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_support.ex.c */
/* C file for ATM Model Suite support functions. */

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/* Symbolic constant for export	*/
#define ATMC_EXPORT	DLLEXPORT

/***** Includes *****/
#include "opnet.h"
#include <string.h>
#include "ams_interfaces_v2.h"
#include "ams_atm_interfaces_v3.h"

/***** External Globals *****/
/* Global list of PVX's */
List*                   pvx_list_ptr;

/***** Constants *****/

/***** Macros *****/

/***** Typedefs *****/

/***** Procdecs *****/
static void	ams_sup_error (const char*, const char*, const char*);

/***** Base Globals *****/

/***** Procedures *****/
ATMC_EXPORT int	ams_neighbor_list_order (const void* a_ndesc_ptr, const void* b_ndesc_ptr);

/* Neighbor notify procedure. */

ATMC_EXPORT AmsT_Neighbor_Data*
ams_neighbor_data_build (void)
	{
	Objid					module_objid;
	Objid					neighbor_objid;
	int						neighbor_count;
	Boolean					match_found;
	int 					instream_count;
	int						outstream_count;
	Objid					stream_objid;
	int						stream_index;
	int						max_instream_index = -1;
	int						max_outstream_index = -1;
	int						max_stream_index;
	int						i, j, list_size;
	AmsT_Neighbor_Data		*ndata_ptr;
	AmsT_Neighbor_Desc		*ndesc_ptr;

	/** This function determines how many streams and other modules are connected 	**/
	/** to this module,  and collects that information and stores it in the data	**/
	/** structure that is returned.  Only neighbors connected by streams are 		**/
	/** considered neighbors.														**/
	FIN (ams_neighbor_data_build ());

	/* Allocate the neighbor data structure. */
	ndata_ptr = (AmsT_Neighbor_Data*) ams_mem_alloc (sizeof (AmsT_Neighbor_Data));	

	/* Initialize the list of neighbor descs. */
	op_prg_list_init (&ndata_ptr->neighbor_list);

	/* Initialize the count of unidentified queue and 	*/
	/* processor modules.								*/
	ndata_ptr->unknown_count = 0;

	/* Obtain the calling module's object ID. */
	ndata_ptr->local_objid = module_objid = op_id_self ();

	/* Determine how many other modules are next to this			*/
	/* module.  Since there may be modules connected by only one	*/
	/* stream, a list of object IDs must be constructed. Start with	*/
	/* the input associations.										*/
	neighbor_count = op_topo_assoc_count (module_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_MODULE);

	/* Loop through the in-neighbors and add each to the list.		*/
	for (i = 0; i < neighbor_count; i++)
		{
		/* Obtain the i-th neighbor's object ID. */
		neighbor_objid = op_topo_assoc (module_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_MODULE, i);
		if (neighbor_objid == OPC_OBJID_INVALID)
			{
			ams_sup_error ("Unable to get object ID of attached module.", OPC_NIL, OPC_NIL);
			}

		/* Determine if this neighbor is connected by a stream. 	*/
		/* Note that the neighbor may be connected by one or more	*/
		/* statistic wires, but no streams. This neighboring module	*/
		/* will not be considered a neighbor for the neighbor		*/
		/* notification code.										*/
		if ((op_topo_connect_count (module_objid, neighbor_objid, OPC_OBJTYPE_STRM) > 0) ||
			(op_topo_connect_count (neighbor_objid, module_objid, OPC_OBJTYPE_STRM) > 0))
			{	
			/* At least one stream connects the modules. Add the 	*/
			/* neighbor to the list. 								*/
			ams_neighbor_desc_add (ndata_ptr, module_objid, neighbor_objid);
			}
		}

	/* Now that the in-associations are stored, loop through the 	*/
	/* out-associations and add any to the list that are not there	*/
	/* already.	 Count the out-association modules.					*/
	neighbor_count = op_topo_assoc_count (module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_MODULE);

	/* Loop through the out-neighbors and add new ones to the list.	*/
	for (i = 0; i < neighbor_count; i++)
		{
		/* Obtain the i-th neighbor's object ID. */
		neighbor_objid = op_topo_assoc (module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_MODULE, i);
		if (neighbor_objid == OPC_OBJID_INVALID)
			{
			ams_sup_error ("Unable to get object ID of attached module.", OPC_NIL, OPC_NIL);
			}
	
		/* Loop through the object ID list and add the object ID	*/
		/* if it is not there already.								*/
		match_found = OPC_FALSE;
		list_size = op_prg_list_size (&ndata_ptr->neighbor_list);
		for (j = 0; j < list_size; j++)
			{
			/* Obtain the j-th neighbor desc. */
			ndesc_ptr = (AmsT_Neighbor_Desc*) op_prg_list_access (&ndata_ptr->neighbor_list, j);
			if (ndesc_ptr == OPC_NIL)
				{
				ams_sup_error ("Unable to get neighbor description from list.", OPC_NIL, OPC_NIL);
				}

			/* Compare the object IDs. */
			if (ndesc_ptr->module_objid == neighbor_objid)
				{
				/* This object ID is already in the list. */
				match_found = OPC_TRUE;
				break;
				}
			}

		/* If the match was not found, potentially add the object ID to	*/
		/* the list.													*/
		if (match_found == OPC_FALSE)
			{
			/* Determine if this neighbor is connected by a stream. 	*/
			/* Note that the neighbor may be connected by one or more	*/
			/* statistic wires, but no streams. This neighboring module	*/
			/* will not be considered a neighbor for the neighbor		*/
			/* notification code.										*/
			if ((op_topo_connect_count (module_objid, neighbor_objid, OPC_OBJTYPE_STRM) > 0) ||
				(op_topo_connect_count (neighbor_objid, module_objid, OPC_OBJTYPE_STRM) > 0))
				{	
				/* At least one stream connects the modules. Add the 	*/
				/* neighbor to the list. 								*/
				ams_neighbor_desc_add (ndata_ptr, module_objid, neighbor_objid);
				}
			}
		}

	/* Sort the list of neighbors to make the object IDs ordered.	*/
	op_prg_list_sort (&ndata_ptr->neighbor_list, ams_neighbor_list_order);

	/* Collect the in and out stream information. 	*/
	/* Determine how many instreams there are. 		*/
	instream_count = op_topo_assoc_count (module_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM);

	/* Loop through the instreams and determine the highest index.	*/
	for (i = 0; i < instream_count; i++)
		{
		/* Obtain the i-th stream object ID and the stream's index. */
		stream_objid = op_topo_assoc (module_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, i);
		if (stream_objid == OPC_OBJID_INVALID ||
			op_ima_obj_attr_get (stream_objid, "dest stream", &stream_index) == OPC_COMPCODE_FAILURE)
			{
			ams_sup_error ("Unable to get destination stream index of attached input stream.",
				OPC_NIL, OPC_NIL);		   
			}

		/* Store the highest value so far. */
		if (stream_index > max_instream_index)
			max_instream_index = stream_index;
		}

	/* Determine how many outstreams there are. */
	outstream_count = op_topo_assoc_count (module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);
 
	/* Loop through the outstreams and determine the highest index.	*/
	for (i = 0; i < outstream_count; i++)
		{
		/* Obtain the i-th stream object ID and the stream's index. */
		stream_objid = op_topo_assoc (module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, i);
		if (stream_objid == OPC_OBJID_INVALID ||
			op_ima_obj_attr_get (stream_objid, "src stream", &stream_index) == OPC_COMPCODE_FAILURE)
				{
				ams_sup_error ("Unable to get source stream index of attached output stream.",
					OPC_NIL, OPC_NIL);
				}		   

		/* Store the highest value so far. */
		if (stream_index > max_outstream_index)
			max_outstream_index = stream_index;
		}

	/* Determine the highest stream index. */
	if (max_outstream_index > max_instream_index)
		max_stream_index = max_outstream_index;
	else
		max_stream_index = max_instream_index;

	/* Set the stream count. */
	ndata_ptr->stream_array_size = max_stream_index + 1;

	/* Allocate the array elements. */
	ndata_ptr->stream_array = (AmsT_Stream_Desc*) 
		ams_mem_alloc (sizeof (AmsT_Stream_Desc) * ndata_ptr->stream_array_size);	

	/* Initialize the array. */
	for (i = 0; i <= max_stream_index; i++)
		{
		/* Initialize the i-th element's fields. */
		ndata_ptr->stream_array [i].in_ndesc_ptr 	= OPC_NIL;
		ndata_ptr->stream_array [i].out_ndesc_ptr  	= OPC_NIL;
		}

    /* Loop through the streams again, this time to 	*/
	/* note in the array those that indices that have	*/
	/* streams.											*/

	/* Loop through the instreams and obtain the next module object IDs.	*/
	for (i = 0; i < instream_count; i++)
		{
		/* Obtain the i-th stream object ID. */
		stream_objid = op_topo_assoc (module_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, i);
		if (stream_objid == OPC_OBJID_INVALID)
			ams_sup_error ("Unable to get object ID of input stream.", OPC_NIL, OPC_NIL);

		/* Obtain the object ID of the module on the other side of the stream. */
		neighbor_objid = op_topo_assoc (stream_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_MODULE, 0);
		if (neighbor_objid == OPC_OBJID_INVALID)
			ams_sup_error ("Unable to get object ID of neighboring module.", OPC_NIL, OPC_NIL);

		/* Obtain the stream's index. */
		if (op_ima_obj_attr_get (stream_objid, "dest stream", &stream_index) == OPC_COMPCODE_FAILURE)
			ams_sup_error ("Unable to get destination stream index of input stream.", OPC_NIL, OPC_NIL);

		/* Cache the next module's object ID. */
		ndata_ptr->stream_array [stream_index].in_ndesc_ptr =
			ams_neighbor_desc_get (ndata_ptr, neighbor_objid);
		}

	/* Loop through the outstreams and obtain the next module object ID's. */
	for (i = 0; i < outstream_count; i++)
		{
		/* Obtain the i-th stream object ID. */
		stream_objid = op_topo_assoc (module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, i);
		if (stream_objid == OPC_OBJID_INVALID)
			ams_sup_error ("Unable to get object ID of output stream.", OPC_NIL, OPC_NIL);

		/* Obtain the object ID of the module on the other side of the stream. */
		neighbor_objid = op_topo_assoc (stream_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_MODULE, 0);
		if (neighbor_objid == OPC_OBJID_INVALID)
			ams_sup_error ("Unable to get object ID of neighboring module.", OPC_NIL, OPC_NIL);

		/* Obtain the stream's index. */
		if (op_ima_obj_attr_get (stream_objid, "src stream", &stream_index) == OPC_COMPCODE_FAILURE)
			ams_sup_error ("Unable to get source stream index of output stream.", OPC_NIL, OPC_NIL);
		
		/* Cache the next module's object ID. */
		ndata_ptr->stream_array [stream_index].out_ndesc_ptr =
			ams_neighbor_desc_get (ndata_ptr, neighbor_objid);
		}

	FRET (ndata_ptr);
	}


ATMC_EXPORT void
ams_neighbor_desc_add (AmsT_Neighbor_Data* ndata_ptr, 
	Objid PRG_ARG_UNUSED(module_objid), Objid neighbor_objid)
	{
	AmsT_Neighbor_Desc*	ndesc_ptr;
	char				msg [128];

	/** This procedure adds the neighbor information to the 	**/
	/** neighbor data data structure.	For queue and processor	**/
	/** modules, the "unknown_count" is incremented.			**/
	FIN (ams_neighbor_desc_add (ndata_ptr, module_objid, neighbor_objid));

	/* Allocate an Objid data structure to store in the list. 	*/
	ndesc_ptr = (AmsT_Neighbor_Desc*) ams_mem_alloc (sizeof (AmsT_Neighbor_Desc));

	/* Set the fields in the neighbor desc. */
	ndesc_ptr->module_objtype = op_id_to_type (neighbor_objid);
	if (ndesc_ptr->module_objtype == OPC_OBJTYPE_INVALID)
		{
		sprintf (msg, "Unable to get object type for object with ID %d.", neighbor_objid);
		ams_sup_error (msg, OPC_NIL, OPC_NIL);
		}
	ndesc_ptr->module_objid = neighbor_objid;
	ndesc_ptr->data_ptr = OPC_NIL;

	/* Depending on the object type, set the appropriate AMS type. */
	switch (ndesc_ptr->module_objtype)
		{
		case OPC_OBJTYPE_PROC:
		case OPC_OBJTYPE_QUEUE:
			{
			ndesc_ptr->module_amstype = AMSC_MTYPE_QPS_UNKNOWN;
			ndata_ptr->unknown_count++;
			break;
			}

		case OPC_OBJTYPE_PTTX:
		case OPC_OBJTYPE_BUTX:
		case OPC_OBJTYPE_RATX:
			{
			ndesc_ptr->module_amstype = AMSC_MTYPE_XMIT;
			break;
			}

		case OPC_OBJTYPE_PTRX:
		case OPC_OBJTYPE_BURX:
		case OPC_OBJTYPE_RARX:
			{
			ndesc_ptr->module_amstype = AMSC_MTYPE_RECV;
			break;
			}

		default:
			{
			ndesc_ptr->module_amstype = AMSC_MTYPE_UNKNOWN;
			break;
			}
		}

	/* Store the neighbor desc in the list. */
	op_prg_list_insert (&ndata_ptr->neighbor_list, ndesc_ptr, OPC_LISTPOS_TAIL);

	FOUT;
	}


ATMC_EXPORT AmsT_Neighbor_Desc*
ams_neighbor_desc_get (AmsT_Neighbor_Data* ndata_ptr, Objid neighbor_objid)
	{
	AmsT_Neighbor_Desc*	ndesc_ptr;
	int					i, list_size;

	/** This procedure returns the pointer to the neighbor desc	**/
	/** data structure for the neighbor with the specified 		**/
	/** object ID.  If no such neighbor exists, OPC_NIL is 		**/
	/** returned.												**/
	FIN (ams_neighbor_desc_get (ndata_ptr, neighbor_objid));

	/* If the neighbor data pointer is nil, it is not possible	*/
	/* to obtain any neighbor descs.  If so, return OPC_NIL.	*/
	if (ndata_ptr == OPC_NIL)
		FRET (OPC_NIL);

	/* Loop through the list of neighbors and try to match the	*/
	/* specified object ID with one in the descriptors.			*/
	list_size = op_prg_list_size (&ndata_ptr->neighbor_list);
	for (i = 0; i < list_size; i++)
		{
		/* Obtain the i-th neighbor desc pointer. */
		ndesc_ptr = (AmsT_Neighbor_Desc*) op_prg_list_access (&ndata_ptr->neighbor_list, i);

		/* Check if the object IDs match. */
		if (ndesc_ptr != OPC_NIL && ndesc_ptr->module_objid == neighbor_objid)
			{
			/* They match, so return the pointer. */
			FRET (ndesc_ptr);
			}
		}

	/* There was no match, so return OPC_NIL. */
	FRET (OPC_NIL);
	}

ATMC_EXPORT AmsT_Neighbor_Desc*
ams_neighbor_desc_get_from_mtype (AmsT_Neighbor_Data* ndata_ptr, int neighbor_mtype)
	{
	AmsT_Neighbor_Desc*	ndesc_ptr;
	int					i, list_size;

	/** This procedure returns the pointer to the neighbor desc	**/
	/** data structure for the neighbor with the specified 		**/
	/** meta type.  If no such neighbor exists, OPC_NIL is 		**/
	/** returned. If more neighbours of the same type exist		**/
	/** the first neighbor will be returned.					**/
	FIN (ams_neighbor_desc_get (ndata_ptr, neighbor_mtype));

	/* If the neighbor data pointer is nil, it is not possible	*/
	/* to obtain any neighbor descs.  If so, return OPC_NIL.	*/
	if (ndata_ptr == OPC_NIL)
		FRET (OPC_NIL);

	/* Loop through the list of neighbors and try to match the	*/
	/* specified meta type with one in the descriptors.			*/
	list_size = op_prg_list_size (&ndata_ptr->neighbor_list);
	for (i = 0; i < list_size; i++)
		{
		/* Obtain the i-th neighbor desc pointer. */
		ndesc_ptr = (AmsT_Neighbor_Desc*) op_prg_list_access (&ndata_ptr->neighbor_list, i);

		/* Check if the object IDs match. */
		if (ndesc_ptr != OPC_NIL && ndesc_ptr->module_amstype == neighbor_mtype)
			{
			/* They match, so return the pointer. */
			FRET (ndesc_ptr);
			}
		}

	/* There was no match, so return OPC_NIL. */
	FRET (OPC_NIL);
	}

	
ATMC_EXPORT int
ams_neighbor_list_order (const void* a_ndesc_ptr_1, const void* b_ndesc_ptr_1)
	{
	int		value;
	AmsT_Neighbor_Desc* a_ndesc_ptr;
	AmsT_Neighbor_Desc* b_ndesc_ptr;
	
	/** This procedure returns  1 if A should be closer to the head of the list. 	**/
	/** This procedure returns -1 if B should be closer to the head of the list. 	**/
	/** This procedure returns  0 if A and B have the same rank.					**/
	FIN (ams_neighbor_list_order (a_ndesc_ptr, b_ndesc_ptr));

	/* Typecast the Neighbor descs													*/
	a_ndesc_ptr = (AmsT_Neighbor_Desc*) a_ndesc_ptr_1;
	b_ndesc_ptr = (AmsT_Neighbor_Desc*) b_ndesc_ptr_1;
	
	if (a_ndesc_ptr->module_objid < b_ndesc_ptr->module_objid)
		value = 1;
	else value = -1;

	FRET (value);
	}


ATMC_EXPORT void
ams_neighbor_notify (AmsT_Neighbor_Data* ndata_ptr, int mtype)
	{
	/** This procedure notifies all queue and processor neighbors of 	**/
	/** current module	of its AMS module type.  This involves sending 	**/
	/** a remote interrupt with the neighbor notify code and an ICI 	**/
	/** with the AMS type and a reference count.						**/
	/** This procedure passes a NIL pointer with the ICI.				**/
	/** Note that this procedure installs an ICI, so the caller 		**/
	/** re-install the ICI that is installed, if any, after this		**/
	/** procedure call.													**/
	FIN (ams_neighbor_notify (ndata_ptr, mtype));

	/* Call the neighbor notify procedure with NIL data pointer. */
	ams_neighbor_notify_data (ndata_ptr, mtype, OPC_NIL);

	FOUT;
	}


ATMC_EXPORT void
ams_neighbor_notify_data (AmsT_Neighbor_Data* ndata_ptr, int mtype, void* client_data_ptr)
	{
	AmsT_Neighbor_Desc*	ndesc_ptr;
	int					neighbor_count;
	Ici*				ici_ptr;
	double				current_time;
	int					i, list_size;
	Evhandle			evh;

	/** This procedure notifies all queue and processor neighbors of 	**/
	/** current module	of its AMS module type.  This involves sending 	**/
	/** a remote interrupt with the neighbor notify code and an ICI 	**/
	/** with the AMS type and a reference count.						**/
	/** This procedure passes the client data pointer in the ICI.		**/
	/** Note that this procedure installs an ICI, so the caller 		**/
	/** re-install the ICI that is installed, if any, after this		**/
	/** procedure call.													**/
	FIN (ams_neighbor_notify_data (ndata_ptr, mtype, client_data_ptr));

	/* Create the ICI that will be used to communicate the module's	*/
	/* AMS type to its neighboring queue and processor modules.		*/
	ici_ptr = op_ici_create ("ams_neighbor_notify");
	if (ici_ptr == OPC_NIL)
		ams_sup_error ("Unable to create ICI for neighbor notification.", OPC_NIL, OPC_NIL);
	
	/* Initialize the ICI's reference count attribute value.	*/
	neighbor_count = 0;

	/* Set the ICI's AMS module type and data pointer attributes. */
	if (op_ici_attr_set (ici_ptr, "module type", mtype) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (ici_ptr, "data ptr", client_data_ptr) == OPC_COMPCODE_FAILURE)
		{
		ams_sup_error ("Unable to set module type or data pointer in neighbor notification ICI.",
			OPC_NIL, OPC_NIL);
		}		   

	/* Install ICI. */
	op_ici_install (ici_ptr);

	/* Obtain the currrent time. */
	current_time = op_sim_time ();

	/* Loop through the neighbors and send a remote interrupt,		*/
	/* which will carry the ICI, to queues and processors.			*/
	list_size = op_prg_list_size (&ndata_ptr->neighbor_list);
	for (i = 0; i < list_size; i++)
		{
		/* Obtain the i-th neighbor's descriptor. */
		ndesc_ptr = (AmsT_Neighbor_Desc*) op_prg_list_access (&ndata_ptr->neighbor_list, i);
		if (ndesc_ptr == OPC_NIL)
			continue;

		/* Determine if the neighbor is a queue or processor. 	*/
		if ((ndesc_ptr->module_objtype == OPC_OBJTYPE_QUEUE) ||
			(ndesc_ptr->module_objtype == OPC_OBJTYPE_PROC))
			{
			/* Send a remote interrupt to the neighbor. */
			evh = op_intrpt_schedule_remote (current_time,
				AMSC_NEIGHBOR_NOTIFY, ndesc_ptr->module_objid);
			if (op_ev_valid (evh) == OPC_FALSE)
				{
				ams_sup_error ("Unable to schedule remote interrupt for neighbor notification.",
					OPC_NIL, OPC_NIL);
				}

			/* Increment the reference count value. */
			neighbor_count++;
			}
		}

	/* Set the ICI's reference count attribute. */
	if (op_ici_attr_set (ici_ptr, "reference count", neighbor_count) == OPC_COMPCODE_FAILURE)
		ams_sup_error ("Unable to set reference count in neighbor notification ICI.",
			OPC_NIL, OPC_NIL);

	FOUT;
	}


ATMC_EXPORT void
ams_neighbor_notify_single (Objid neighbor_objid, int mtype)
	{
	Ici*		ici_ptr;
	double		current_time;
	Evhandle	evh;

	/** This procedure notifies one neighbor of current module of	**/
	/** its AMS module type.  This involves sending a remote 		**/
	/** interrupt with the neighbor notify code and an ICI with the	**/
	/** AMS type and a reference count.								**/
	/** Note that this procedure installs an ICI, so the caller 	**/
	/** re-install the ICI that is installed, if any, after this	**/
	/** procedure call.												**/
	FIN (ams_neighbor_notify_single (neighbor_objid, mtype));

	/* Create the ICI that will be used to communicate the module's	*/
	/* AMS type to its neighboring queue and processor modules.		*/
	ici_ptr = op_ici_create ("ams_neighbor_notify");
	if (ici_ptr == OPC_NIL)
		ams_sup_error ("Unable to create neighbor notification ICI.", OPC_NIL, OPC_NIL);
	
	/* Set the ICI's reference count attribute to one, since	*/
	/* only one neighbor will receive this ICI.  Also set the	*/
	/* AMS module type and data pointer attributes.				*/
	if (op_ici_attr_set (ici_ptr, "reference count", 1) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (ici_ptr, "module type", mtype) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (ici_ptr, "data ptr", OPC_NIL) == OPC_COMPCODE_FAILURE)
		{
		ams_sup_error ("Unable to attributes in neighbor notification ICI.", OPC_NIL, OPC_NIL);
		}

	/* Install ICI. */
	op_ici_install (ici_ptr);

	/* Obtain the currrent time. */
	current_time = op_sim_time ();

	/* Send a remote interrupt to the neighbor. */
	evh = op_intrpt_schedule_remote (current_time, AMSC_NEIGHBOR_NOTIFY, neighbor_objid);
	if (op_ev_valid (evh) == OPC_FALSE)
		ams_sup_error ("Unable to schedule remote interrupt for neighbor notification.",
			OPC_NIL, OPC_NIL);

	FOUT;
	}


ATMC_EXPORT void
ams_neighbor_notify_ici_clear (Ici* ici_ptr)
	{
	int		reference_count;

	/** This process decrements the reference count on the ICI, if	**/
	/** the count then 0, the ICI is destroyed.						**/
	FIN (ams_neighbor_notify_ici_clear (ici_ptr));

	/* Obtain the ICI's reference count attribute value. */
	if (op_ici_attr_get (ici_ptr, "reference count", &reference_count) == OPC_COMPCODE_FAILURE)
		ams_sup_error ("Unable to get reference count from neighbor notification ICI.",
			OPC_NIL, OPC_NIL);		   

	/* If the count is 1, then this is the last module that will	*/
	/* ever reference this ICI.  If so, destroy the ICI, otherwise	*/
	/* just decrement the ICI's reference count.					*/
	if (reference_count <= 1)
		op_ici_destroy (ici_ptr);
	else
		{
		if (op_ici_attr_set (ici_ptr, "reference count", --reference_count) == OPC_COMPCODE_FAILURE)
			{
			ams_sup_error ("Unable to set reference count in neighbor notification ICI.",
				OPC_NIL, OPC_NIL);		   
			}
		}

	FOUT;
	}


ATMC_EXPORT void
ams_neighbor_interrupt_handle (AmsT_Neighbor_Data* ndata_ptr, 
	AmsT_Interrupt_Proc intrpt_proc, void* state_ptr)
	{
	AmsT_Neighbor_Desc*		ndesc_ptr;
	Ici*					ici_ptr;
	Objid					neighbor_objid;
	Objid					module_objid;
	int						module_type;
	char					disp_string1 [256];
	char					disp_string2 [256];
	char					disp_string3 [64];
	char					disp_string4 [64];

	/** This procedure handles the remote interrupt that notifies	**/
	/** the module of a neighbor's type.  This procedure fills in	**/
	/** the neighbor descriptor array elements and destroys the ICI	**/
	/** if required.  This procedure calls the specified interrupt	**/
	/** procedure; this allows the caller to create and/or manage	**/
	/** specialized data structures.								**/
	FIN (ams_neighbor_interrupt_handle (ndata_ptr, intrpt_proc, state_ptr));

	/* Obtain this module's object ID. */
	module_objid = op_id_self ();

	/* Obtain the neighbor's object ID. */
	neighbor_objid = op_intrpt_source ();
	if (neighbor_objid == OPC_OBJID_INVALID)
		ams_sup_error ("Unable to get object ID of interrupt source.", OPC_NIL, OPC_NIL);

	/* Obtain the ICI pointer. */
	ici_ptr = op_intrpt_ici ();
	if (ici_ptr == OPC_NIL)
		ams_sup_error ("Unable to get ICI accompanying neighbor notification interrupt.",
			OPC_NIL, OPC_NIL);		   

	/* Obtain the neighbor's AMS type and data pointer from the ICI. */
	if (op_ici_attr_get (ici_ptr, "module type", &module_type) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_get (ici_ptr, "data ptr", &ndata_ptr->temp_data_ptr) == OPC_COMPCODE_FAILURE)
		{
		ams_sup_error ("Unable to get module type or data pointer from neighbor notification ICI.",
			OPC_NIL, OPC_NIL);
		}		   

	/* Obtain the neighbor desc pointer. */
	ndesc_ptr = ams_neighbor_desc_get (ndata_ptr, neighbor_objid);

	/* Verify that this module is actually a neighbor. */
	if (ndesc_ptr == OPC_NIL)
		{
		/* This is not a neighbor.  Issue an error	*/
		/* message and terminate the simulation.	*/
		ams_objid_convert (neighbor_objid, disp_string3);
		ams_objid_convert (module_objid, disp_string4);
		sprintf (disp_string1,
			"Module (object ID = %s) received neighbor notify message from", disp_string3);
		sprintf (disp_string2,
			"module (object ID = %s), which is not a neighbor module.", disp_string4);
		ams_sup_error (disp_string1, disp_string2, OPC_NIL);
		}

	/* Verify that this is the first and only neighbor 	*/
	/* notify from this neighbor.						*/
	if (ndesc_ptr->module_amstype != AMSC_MTYPE_QPS_UNKNOWN)
		{
		/* The neighbor module has already sent a neighbor notify. Issue an	*/
		/* error message and quit the sim. Construct message.				*/
		ams_objid_convert (neighbor_objid, disp_string3);
		ams_objid_convert (module_objid, disp_string4);
		sprintf (disp_string1,
			"Module (object ID = %s) received second neighbor notify message from", disp_string3);
		sprintf (disp_string2,
			"module (object ID = %s).  Only one neighbor notify message should be ", disp_string4);
		ams_sup_error (disp_string1, disp_string2, "sent by a module.");
		}

	/* The module type has not been set. Set it. */
	ndesc_ptr->module_amstype = module_type;

	/* Decrement the "unknown" count.		*/
	ndata_ptr->unknown_count--;

	/* Clear the ICI: decrement the reference count */
	/* and possibly destroy the ICI.				*/
	ams_neighbor_notify_ici_clear (ici_ptr);

	/* Call the interrupt procedure. */
	intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr);

	FOUT;
	}


ATMC_EXPORT Boolean
ams_neighbor_notify_is_complete (AmsT_Neighbor_Data* ndata_ptr)
	{
	/** This procedure returns OPC_TRUE if all of the neighbors'	**/
	/** notifications have been received; if not, then OPC_FALSE is	**/
	/** returned.													**/
	FIN (ams_neighbor_notify_is_complete (ndata_ptr));

	/* If the data pointer is NIL, then no neighbor information	has	*/
	/* been received.												*/
	if (ndata_ptr == OPC_NIL)
		FRET (OPC_FALSE);

	/* If the unknown count is greater than 0, some neighbors have	*/
	/* not notified the module of their AMS type yet.				*/
	if (ndata_ptr->unknown_count > 0)
		FRET (OPC_FALSE);

	/* All neighbors are accounted for. */
	FRET (OPC_TRUE);
	}


ATMC_EXPORT void
ams_neighbor_desc_print (AmsT_Neighbor_Desc* ndesc_ptr, AmsT_Desc_Print_Proc desc_print_proc)
	{
	char				objid_string [128];
	char				type_string [128];

	/** This procedure prints the information about a neighbor module that	**/
	/** is stored in the specified data structure, and the data print proc	**/
	/** is called to display any specific data information.					**/
	FIN (ams_neighbor_desc_print (ndesc_ptr, data_print_proc));

	/* Print header. */
	printf ("\nNeighbor information:\n");

	/* Print the generic data. */
	ams_objid_convert (ndesc_ptr->module_objid, objid_string);
	printf ("    module object ID (%s)\n", objid_string);

	ams_objtype_convert (ndesc_ptr->module_objtype, type_string);
	printf ("    module object type (%s)\n", type_string);

	ams_amstype_convert (ndesc_ptr->module_amstype, type_string);
	printf ("    module AMS type (%s)\n", type_string);

	/* Print the special information as specified by the caller. */
	desc_print_proc (ndesc_ptr);

	FOUT;
	}


ATMC_EXPORT void
ams_neighbor_data_print (AmsT_Neighbor_Data* ndata_ptr, AmsT_Desc_Print_Proc desc_print_proc)
	{
	AmsT_Neighbor_Desc	*ndesc_ptr;
	int					i, list_size;
	char				stream_string [128];
	char				in_string [128];
	char				out_string [128];
	char				title_string [128];

	/** Print the contents of the neighbor data.  The data-specific print 	**/
	/** handler is called on the data pointer.								**/
	FIN (ams_neighbor_data_print (ndata_ptr, data_print_proc));

	if (ndata_ptr == OPC_NIL)
		{
		printf ("\nNo neighbor information has been obtained yet.\n\n");
		}
    else
		{
		/* Generate introductory title. */
		sprintf (title_string, "Module (object ID %d) neighbor information:", ndata_ptr->local_objid);

		/* Display introductory title. */
		printf ("\n%s\n\n", title_string);

		/* Display neighbor count information. */
		list_size = op_prg_list_size (&ndata_ptr->neighbor_list);
		printf ("Number of neighbor modules: %d\n", list_size);
		printf ("Number of neighbor module notifications received: %d\n",
			list_size - ndata_ptr->unknown_count);

		/* Loop through the neighbors and print the information. */
		for (i = 0; i < list_size; i++)
			{
			/* Obtain the i-th neighbor desc pointer. */
			ndesc_ptr = (AmsT_Neighbor_Desc*) op_prg_list_access (&ndata_ptr->neighbor_list, i);
			if (ndesc_ptr == OPC_NIL)
				printf ("** unable to get neighbor record %d from list **\n", i);

			/* Print the neighbor's information. */
			ams_neighbor_desc_print (ndesc_ptr, desc_print_proc);
			}

		/* Add an extra blank line. */
		printf ("\n");

		/* Print the stream information. */
		printf ("%16s%14s%14s\n", "Stream Index", "From Module", "To Module"); 
		printf ("%16s%14s%14s\n", "------------", "-----------", "---------"); 
		if (ndata_ptr->stream_array_size == 0)
			printf ("(None)\n");
		else
			{
			/* Loop through the streams and print the information. */
			for (i = 0; i < ndata_ptr->stream_array_size; i++)
				{
				/* Generate the component information strings. */
				sprintf (stream_string, "%d", i);
				if (ndata_ptr->stream_array [i].in_ndesc_ptr == OPC_NIL)
					strcpy (in_string, "(none)");
				else sprintf (in_string, "%d", ndata_ptr->stream_array [i].in_ndesc_ptr->module_objid);
				if (ndata_ptr->stream_array [i].out_ndesc_ptr == OPC_NIL)
					strcpy (out_string, "(none)");
				else sprintf (out_string, "%d", ndata_ptr->stream_array [i].out_ndesc_ptr->module_objid);

				/* Print the component strings. */
				printf ("%16s%14s%14s\n", stream_string, in_string, out_string); 
				}
			}

		/* Add a final extra blank line. */
		printf ("\n");
		}

	FOUT;
	}	


ATMC_EXPORT void
ams_neighbor_desc_print_noop (AmsT_Neighbor_Desc* PRG_ARG_UNUSED(ndesc_ptr))
	{
	/** This procedure is used by process models that will print	**/
	/** out the contents of the neighbor descriptor, but will not	**/
	/** print any special information via the data_ptr field.		**/
	FIN (ams_neighbor_desc_print_noop (ndesc_ptr));

	/* Do nothing. */

	FOUT;
	}


ATMC_EXPORT void
ams_neighbor_interrupt_noop (AmsT_Neighbor_Data* PRG_ARG_UNUSED(ndata_ptr), 
	AmsT_Neighbor_Desc* PRG_ARG_UNUSED(ndesc_ptr), 
	void* PRG_ARG_UNUSED(state_ptr))
	{
	/** This procedure will be used by process models that do not	**/
	/** have any special neighbor notify processing to do within	**/
	/** the procedure ams_neighbor_interrupt_handle().				**/
	FIN (ams_neighbor_interrupt_noop (ndata_ptr, ndesc_ptr, state_ptr));

	/* Do nothing. */

	FOUT;
	}


ATMC_EXPORT void
ams_neighbor_verify (AmsT_Neighbor_Verify_Desc* vdesc_ptr)
	{
	char	error_string1 [256];
	char	error_string2 [256];
	Objid	stream_id;
	int		stream_count;

	/** This procedure verifies the neigbhor module based on	**/
	/** several criteria: another module has not claimed itself	**/
	/** to be of the same type, and that the correct number of	**/
	/** streams go to and from the neighbor module. The passed	**/
	/** in variable pointers will permit this procedure to fill	**/
	/** in the variables with the neighbor object ID and 		**/
	/** stream indices.	 If an error is detected, an error 		**/
	/** message will be issued and the simulation terminated.	**/
	FIN (ams_neighbor_verify (vdesc_ptr));

	/* Verify that this the first module of the specified type. */
	/* Only check if the neighbor id pointer is not nil.		*/
	if (vdesc_ptr->nbr_id_ptr != OPC_NIL)
		{
		if (*vdesc_ptr->nbr_id_ptr != OPC_OBJID_NULL)
			{
			/* There is another module of this type. Issue error	*/
			/* message and terminate simulation.					*/
			ams_amstype_convert (vdesc_ptr->nbr_type, error_string2);
			sprintf (error_string1, "of AMS module (%s).  Only one module of that type",
				error_string2);
			ams_sup_error ("Process received a second neighbor notification of the same type",
				error_string1, "is allowed to be connected to this module.");		   
			}

		/* Set the neighbor id. */
		*vdesc_ptr->nbr_id_ptr = vdesc_ptr->nbr_id;
		}
		
	/* Verify that there is the correct stream count from the neigbhor module.	*/
	stream_count = op_topo_connect_count (vdesc_ptr->nbr_id, vdesc_ptr->mod_id, OPC_OBJTYPE_STRM);
	if (stream_count != vdesc_ptr->from_nbr_strm_cnt)
		{
		/* There is an incorrect number of streams from the neighbor module. 	*/
		/* Issue error message and terminate the simulation.					*/
		sprintf (error_string1, "There must be exactly %d stream(s) from the %s module",
			vdesc_ptr->from_nbr_strm_cnt, vdesc_ptr->nbr_name);
		sprintf (error_string2,	"to the %s module.  This is not the case.", vdesc_ptr->mod_name);
		ams_sup_error (error_string1, error_string2, OPC_NIL);
		}

	/* Set the from neighbor stream index, if the pointer is not nil. */
	if (vdesc_ptr->from_nbr_strm_index_ptr != OPC_NIL)
		{
		/* Obtain the stream index. */
		stream_id = op_topo_connect (vdesc_ptr->nbr_id, vdesc_ptr->mod_id, OPC_OBJTYPE_STRM, 0);
		if (op_ima_obj_attr_get (stream_id, "dest stream", vdesc_ptr->from_nbr_strm_index_ptr)
			== OPC_COMPCODE_FAILURE)
			{
			ams_sup_error ("Unable to get destination stream index from stream.", OPC_NIL, OPC_NIL);
			}
		}

	/* Verify that there is the correct stream count to the neighbor module. */
	stream_count = op_topo_connect_count (vdesc_ptr->mod_id, vdesc_ptr->nbr_id, OPC_OBJTYPE_STRM);
	if (stream_count != vdesc_ptr->to_nbr_strm_cnt)
		{
		/* There is an incorrect number of streams to the neighbor module. 	*/
		/* Issue error message and terminate the simulation.				*/
		sprintf (error_string1, "There must be exactly %d stream(s) to the %s module",
			vdesc_ptr->to_nbr_strm_cnt, vdesc_ptr->nbr_name);
		sprintf (error_string2,	"from the %s module.  This is not the case.", vdesc_ptr->mod_name);
		ams_sup_error (error_string1, error_string2, OPC_NIL);
		}

	/* Set the to neighbor stream index, if the pointer is not nil. */
	if (vdesc_ptr->to_nbr_strm_index_ptr != OPC_NIL)
		{
		/* Obtain the stream index. */
		stream_id = op_topo_connect (vdesc_ptr->mod_id, vdesc_ptr->nbr_id, OPC_OBJTYPE_STRM, 0);
		if (stream_id == OPC_OBJID_INVALID ||
			op_ima_obj_attr_get (stream_id, "src stream", vdesc_ptr->to_nbr_strm_index_ptr)
				== OPC_COMPCODE_FAILURE)
			{
			ams_sup_error ("Unable to get source stream index from stream.", OPC_NIL, OPC_NIL);
			}
		}

	FOUT;
	}


/* Constant-to-string conversion procedures. */

ATMC_EXPORT void
ams_objid_convert (Objid objid, char* string)
	{
	/** This procedure converts an object ID into a string, 		**/
	/** using conventions for the dynamic neighbor notification.	**/
	FIN (ams_objid_convert (objid, string));

	/* Switch off of the objid value. */
	switch (objid)
		{
		case OPC_OBJID_NULL:
		case OPC_OBJID_INVALID:
			{
			/* This indicates that there is no module. */
			strcpy (string, "none");
			break;
			}

		default:
			{
			/* Convert the integer value to a string. */
			sprintf (string, "%d", objid);
			break;
			}
		}
	FOUT;
	}


ATMC_EXPORT void
ams_amstype_convert (int mtype, char* string)
	{
	/** This procedure converts an AMS module type into a string,	**/
	/** using conventions for the dynamic neighbor notification.	**/
	FIN (ams_amstype_convert (mtype, string));

	/* Switch off of the mtype value. */
	switch (mtype)
		{
		case AMSC_MTYPE_UNKNOWN:
			{
			strcpy (string, "unknown");
			break;
			}

		case AMSC_MTYPE_CALL_CONTROL:
			{
			strcpy (string, "ATM Call Control");
			break;
			}

		case AMSC_MTYPE_ATM_SIG:
			{
			strcpy (string, "ATM Signaling");
			break;
			}

		case AMSC_MTYPE_ATM_SWITCH:
			{
			strcpy (string, "ATM switch");
			break;
			}

		case AMSC_MTYPE_ATM_LAYER:
			{
			strcpy (string, "ATM layer interface");
			break;
			}

		case AMSC_MTYPE_ATM_XLATE:
			{
			strcpy (string, "ATM VPI[/VCI] translation");
			break;
			}

		case AMSC_MTYPE_ATM_CLIENT:
			{
			strcpy (string, "ATM client");
			break;
			}

		case AMSC_MTYPE_AAL:
			{
			strcpy (string, "AAL");
			break;
			}

		case AMSC_MTYPE_XMIT:
			{
			strcpy (string, "transmitter");
			break;
			}
		
		case AMSC_MTYPE_RECV:
			{
			strcpy (string, "receiver");
			break;
			}
		
		case AMSC_MTYPE_QPS_UNKNOWN:
			{
			strcpy (string, "unidentified queue or processor");
			break;
			}
		
		default:
			{
			strcpy (string, "error: unrecognized value");
			break;
			}
		}

	FOUT;
	}


ATMC_EXPORT void
ams_objtype_convert (int mtype, char * string)
	{
	/** This procedure converts an object type into a string.		**/
	/** Only module types are handled.								**/
	FIN (ams_objtype_convert (mtype, string));

	/* Switch off of the mtype value. */
	switch (mtype)
		{
		case OPC_OBJTYPE_PROC:
			{
			strcpy (string, "processor");
			break;
			}

		case OPC_OBJTYPE_QUEUE:
			{
			strcpy (string, "queue");
			break;
			}

		case OPC_OBJTYPE_IGEN:
			{
			strcpy (string, "ideal generator");
			break;
			}

		case OPC_OBJTYPE_CGEN:
			{
			strcpy (string, "clocked generator");
			break;
			}

		case OPC_OBJTYPE_PTTX:
			{
			strcpy (string, "point-to-point transmitter");
			break;
			}

		case OPC_OBJTYPE_PTRX:
			{
			strcpy (string, "point-to-point receiver");
			break;
			}

		case OPC_OBJTYPE_BUTX:
			{
			strcpy (string, "bus transmitter");
			break;
			}

		case OPC_OBJTYPE_BURX:
			{
			strcpy (string, "bus receiver");
			break;
			}

		case OPC_OBJTYPE_RATX:
			{
			strcpy (string, "radio transmitter");
			break;
			}

		case OPC_OBJTYPE_RARX:
			{
			strcpy (string, "radio receiver");
			break;
			}

		case OPC_OBJTYPE_ANT:
			{
			strcpy (string, "antenna");
			break;
			}

		default:
			{
			strcpy (string, "error: unrecognized value");
			break;
			}
		}

	FOUT;
	}


ATMC_EXPORT void
ams_qos_class_index_to_string_convert (int class_index, char * class_string)
	{

	/** This procedure sets the class string value specified by	**/
	/** the class index.  If there is no match, then the 		**/
	/** a string indicating an invalid value is set.			**/
	FIN (ams_qos_class_index_to_string_convert (class_index, class_string));

	/* Switch off of the class index value. */
	switch (class_index)
		{
		case AMSC_QOS_CLASS_UNDEF:
			{
			strcpy (class_string, "AMSC_QOS_CLASS_UNDEF");
			break;
			}

		case AMSC_QOS_CLASS_CBR:
			{
			strcpy (class_string, "AMSC_QOS_CLASS_CBR");
			break;
			}

		case AMSC_QOS_CLASS_RT_VBR:
			{
			strcpy (class_string, "AMSC_QOS_CLASS_RT_VBR");
			break;
			}

		case AMSC_QOS_CLASS_NRT_VBR:
			{
			strcpy (class_string, "AMSC_QOS_CLASS_NRT_VBR");
			break;
			}

		case AMSC_QOS_CLASS_ABR:
			{
			strcpy (class_string, "AMSC_QOS_CLASS_ABR");
			break;
			}
			
		case AMSC_QOS_CLASS_UBR:
			{
			strcpy (class_string, "AMSC_QOS_CLASS_UBR");
			break;
			}
			
		default:
			{
			sprintf (class_string, "Invalid value (%d)", class_index);
			break;
			}
		}

	FOUT;
	}


ATMC_EXPORT void
ams_qos_class_char_to_index_convert (char * class_char, int * class_index_ptr)
    {

    /** This procedure sets the class index value specified by  **/
    /** the class character.  If there is no match, then the    **/
    /** value AMSC_QOS_CLASS_UNDEF is set in the class index.   **/
    FIN (ams_qos_class_char_to_index_convert (class_char, class_index_ptr));

    /* Switch off of the class character value. */
    if (strcmp (class_char, "CBR") == 0)
        {
        *class_index_ptr = AMSC_QOS_CLASS_CBR;
        }

    else if (strcmp (class_char, "RT_VBR") == 0)
        {
        *class_index_ptr = AMSC_QOS_CLASS_RT_VBR;
        }

    else if (strcmp (class_char, "NRT_VBR") == 0)
        {
        *class_index_ptr = AMSC_QOS_CLASS_NRT_VBR;
        }

    else if (strcmp (class_char, "ABR") == 0)
        {
        *class_index_ptr = AMSC_QOS_CLASS_ABR;
        }

    else if (strcmp (class_char, "UBR") == 0)
        {
        *class_index_ptr = AMSC_QOS_CLASS_UBR;
        }
    else if (strcmp (class_char, "None") == 0)
        {
        *class_index_ptr = AMSC_QOS_CLASS_UNDEF;
        }

    FOUT;
    }



/***** Event storage and retrieval procedures. *****/
ATMC_EXPORT void
ams_event_store (List * event_q_ptr)
	{
	AmsT_Event_Info*	event_ptr;

	/** This procedure stores the pertinent information	about the		 	**/
	/** interrupt, so that the interrupt may be handled at a later time. 	**/
	/** If the event is a packet arrival, signalled by a stream interrupt, 	**/
	/** then leave the packet on the stream. The packet will be retrieved 	**/
	/** when the event is handled by the process. All events are expected 	**/
	/** at simulation time 0.0.	If any event is attempted to be stored 		**/
	/** after that time, then an error message is issued and the simulation	**/
	/** terminated.															**/
	FIN (ams_event_store (event_q_ptr));

	/* Verify that the time is 0.0. */
	if (op_sim_time () != 0.0)
		{
		/* The simulation time is not 0.0.  Issue error message and */
		/* terminate the simulation.								*/
		op_sim_end ("Attempted to store event with procedure 'ams_event_store()' after",
			"simulation time 0.0.  Only events at time 0.0 may be stored for",
			"later execution.  Expected problem: 'ams_neighbor_notify_is_complete()'",
			"is returning OPC_FALSE, since some module is not notifying this module.");
		}

	/* Allocate the event. */
	event_ptr = (AmsT_Event_Info*) ams_mem_alloc (sizeof (AmsT_Event_Info));

	/* The allocation succeeded, so fill in the fields.	*/
	event_ptr->intrpt_type = op_intrpt_type ();
	event_ptr->intrpt_source = op_intrpt_source ();
	if (event_ptr->intrpt_type == OPC_INTRPT_STRM)
		event_ptr->intrpt_strm = op_intrpt_strm ();
	else
		event_ptr->intrpt_code = op_intrpt_code ();
	event_ptr->intrpt_ici = op_intrpt_ici ();

	/* Store the event in the FIFO queue. */
	op_prg_list_insert (event_q_ptr, event_ptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}		


ATMC_EXPORT AmsT_Event_Info*
ams_event_remove (List * event_q_ptr)
	{
	AmsT_Event_Info*	event_ptr;

	/** This procedure removes the next event from the event	**/
	/** queue.  If there are none, then an error message is		**/
	/** issued and the simulation terminated.					**/
	FIN (ams_event_remove (event_q_ptr));

	/* Obtain the next event in the queue. */
	event_ptr = (AmsT_Event_Info*) op_prg_list_remove (event_q_ptr, OPC_LISTPOS_HEAD);

	if (event_ptr == OPC_NIL)
		{
		/* There is no next event. Issue error		*/
		/* message and terminate the simulation.	*/
		ams_sup_error ("There are no more events in the stored event queue for this process.",
			OPC_NIL, OPC_NIL);		   
		}
	
	FRET (event_ptr);
	}


/***** Memory Allocation *****/
ATMC_EXPORT void*
ams_mem_alloc (int size)
	{
	void*		ptr;

	/** Allocate and return memory with size indicated.	If the	**/
	/** allocation fails, then an error	message is displayed 	**/
	/** and the simulation terminated.							**/
	FIN (ams_mem_alloc (ptr));

	/* Attempt to allocate the memory required. */
	ptr = (void*) op_prg_mem_alloc (size);

	/* Check that the allocation succeeded. */
	if (ptr == OPC_NIL)
		{
		/* Allocation failed.  Issue error message and terminate simulation. */
		ams_sup_error ("Unable to allocate required data structures.",
			"Model requires more memory than is currently available.", OPC_NIL);
		}

	FRET (ptr);
	}


ATMC_EXPORT void
ams_mem_free (void * mem_ptr)
	{
	/** This procedure frees the memory specified by mem_ptr. **/
	FIN (ams_mem_free (mem_ptr));

	/* Free the memory. */
	op_prg_mem_free (mem_ptr);

	FOUT;
	}

/** Null alloc and dealloc procedures when passig structure **/
/* data types in packets.                                   **/
void*
ams_support_null_copy_proc (void* data_ptr)
    {
    /** Simply return the value that was passed in.         **/
    FIN (ams_support_null_copy_proc (data_ptr))
 
    FRET (data_ptr);
    }
 
void
ams_support_null_dealloc_proc (void * PRG_ARG_UNUSED(data_ptr))
    {
    /** DO nothing                                           **/
    FIN (ams_support_null_dealloc_proc (data_ptr))
 
    FOUT;
    }

ATMC_EXPORT void*
ams_array_elements_add (void * array, int count, int add_count, int elem_size)
	{
	void*		new_array;

	/** This procedure allocates a new array of elements of	**/
	/** the specified size and copies the elements of the	**/
	/** original array into the new array.  The old array	**/
	/** is deallocated and the new array is returned.		**/
	FIN (ams_array_elements_add (<args>));

	/* Allocate the array. If this fails, the called 	*/
	/* procedure will handle the error.					*/
	new_array = ams_mem_alloc ((count + add_count) * elem_size);

	/* If there were any elements previously, copy 		*/
	/* them into the new array.							*/
	if (count != 0)
		{
		/* Copy the old array into the new array. */
		op_prg_mem_copy (array, new_array, count * elem_size);

		/* Deallocate the old array. */
		op_prg_mem_free (array);
		}

	/* Return the new array pointer. */
	FRET (new_array);
	}


/***** Traffic contract procedures. *****/
ATMC_EXPORT void
ams_traffic_contract_destroy (AmsT_Traf_Contract * traf_contract_ptr)
	{
	/** This procedure deallocates the specified traffic contract	**/
	/** data structure.												**/
	FIN (ams_traffic_contract_destroy (traf_contract_ptr));

	/* Free the memory allocated for the connection name			*/
	/* Connection names are specified only for PVX and SPVX			*/
	if (traf_contract_ptr->connection_name != OPC_NIL)
		op_prg_mem_free (traf_contract_ptr->connection_name);
	
	/* Free the memory allocated for the connection description		*/
	/* Connection descriptions are specified only for PVX and SPVX	*/
	if (traf_contract_ptr->connection_description != OPC_NIL)
		op_prg_mem_free (traf_contract_ptr->connection_description);
	
	/* Free the memory allocated for the characteristic names */
	if (traf_contract_ptr->in_char_name != OPC_NIL)
		op_prg_mem_free (traf_contract_ptr->in_char_name);
	if (traf_contract_ptr->out_char_name != OPC_NIL)
		op_prg_mem_free (traf_contract_ptr->out_char_name);
	
	/* Destroy the list of Preferred Routes.		*/
	if (traf_contract_ptr->pref_rte_list_ptr != OPC_NIL)
		{
		op_prg_list_free (traf_contract_ptr->pref_rte_list_ptr);
		op_prg_mem_free (traf_contract_ptr->pref_rte_list_ptr);
		traf_contract_ptr->pref_rte_list_ptr = OPC_NIL;
		}

	/* Destroy the traffic contract data structure. */
	ams_mem_free (traf_contract_ptr);

	FOUT;
	}


ATMC_EXPORT AmsT_Traf_Contract*
ams_traffic_contract_copy (AmsT_Traf_Contract *	traf_contract_ptr)
	{
	AmsT_Traf_Contract*		traf_contract_copy_ptr;
	AmsT_Pref_Node*			pref_rte_node;
	AmsT_Pref_Node*			tmp_pref_rte_node;
	int						i, no_nodes_in_pref_rte = 0;

	/** This procedure copies the specified	**/
	/** traffic contract data structure.	**/
	FIN (ams_traffic_contract_copy (traf_contract_ptr));

	/* Allocate another traffic contract data structure.	*/
	traf_contract_copy_ptr = (AmsT_Traf_Contract*) ams_mem_alloc (sizeof (AmsT_Traf_Contract));

	/* Copy the contents. */
	op_prg_mem_copy (traf_contract_ptr, traf_contract_copy_ptr, sizeof (AmsT_Traf_Contract));

	/* Allocate storage for the connection name and copy it	*/
	/* if there exists a name for this connection			*/
	/* Connection names are specified only for PVX and SPVX	*/
	if (traf_contract_ptr->connection_name != OPC_NIL)
		{
		traf_contract_copy_ptr->connection_name = 
			(char*) op_prg_mem_alloc ((strlen (traf_contract_ptr->connection_name) + 1) * sizeof (char));
		strcpy (traf_contract_copy_ptr->connection_name, traf_contract_ptr->connection_name);
		}
	
	/* Allocate storage for the connection description and copy it	*/
	/* if there exists a description for this connection			*/
	/* Connection descriptions are specified only for PVX and SPVX	*/
	if (traf_contract_ptr->connection_description != OPC_NIL)
		{
		traf_contract_copy_ptr->connection_description = 
			(char*) op_prg_mem_alloc ((strlen (traf_contract_ptr->connection_description) + 1) * sizeof (char));
		strcpy (traf_contract_copy_ptr->connection_description, traf_contract_ptr->connection_description);
		}

	/* Copy the incoming & outgoing characteristic names	*/
	/* if they exist for this connection. Characteristic	*/
	/* names are specified only for PVX and SPVX conns		*/
	if (traf_contract_ptr->in_char_name != OPC_NIL)
		{
		traf_contract_copy_ptr->in_char_name = 
			(char*) op_prg_mem_alloc ((strlen (traf_contract_ptr->in_char_name) + 1) * sizeof (char));
		strcpy (traf_contract_copy_ptr->in_char_name, traf_contract_ptr->in_char_name);
		}
		
	if (traf_contract_ptr->out_char_name != OPC_NIL)
		{
		traf_contract_copy_ptr->out_char_name = 
			(char*) op_prg_mem_alloc ((strlen (traf_contract_ptr->out_char_name) + 1) * sizeof (char));
		strcpy (traf_contract_copy_ptr->out_char_name, traf_contract_ptr->out_char_name);
		}
	
	/* Copy the list of Preferred Routes.	*/
	if (traf_contract_ptr->pref_rte_list_ptr != OPC_NIL)
		{
		traf_contract_copy_ptr->pref_rte_list_ptr = op_prg_list_create ();
		no_nodes_in_pref_rte = op_prg_list_size (traf_contract_ptr->pref_rte_list_ptr);

		for (i = 0; i < no_nodes_in_pref_rte; i++)
			{
			tmp_pref_rte_node = (AmsT_Pref_Node*) op_prg_list_access (traf_contract_ptr->pref_rte_list_ptr, i);

			pref_rte_node = (AmsT_Pref_Node*) op_prg_mem_alloc (sizeof (AmsT_Pref_Node));
			strcpy (pref_rte_node->pref_node_name, tmp_pref_rte_node->pref_node_name);
			strcpy (pref_rte_node->pref_port_name, tmp_pref_rte_node->pref_port_name);

			op_prg_list_insert (traf_contract_copy_ptr->pref_rte_list_ptr, pref_rte_node, OPC_LISTPOS_TAIL);
			}
		}
	else
		{
		traf_contract_copy_ptr->pref_rte_list_ptr = OPC_NIL;
		}
		
	FRET (traf_contract_copy_ptr);
	}

/** QoS Parameters allocation and deallocation function	*/ 
ATMC_EXPORT void
ams_qos_parms_destroy (AmsT_QoS_Parms *	qos_params_ptr)
	{

	/** This procedure deallocates the specified QOS parameters	    **/
	/** data structure.												**/
	FIN (ams_qos_parms_destroy (qos_params_ptr));

	/* Destroy the QOS Parms data structure. */
	ams_mem_free (qos_params_ptr);

	FOUT;
	}

ATMC_EXPORT AmsT_QoS_Parms*
ams_qos_parms_copy (AmsT_QoS_Parms * qos_params_ptr)
	{
	AmsT_QoS_Parms*		qos_parms_copy_ptr;

	/** This procedure copies the specified	**/
	/** traffic contract data structure.	**/
	FIN (ams_qos_parms_copy (qos_params_ptr));

	/* Allocate another QoS Parms data structure. */
	qos_parms_copy_ptr = (AmsT_QoS_Parms*) op_prg_mem_copy_create (qos_params_ptr, sizeof (AmsT_QoS_Parms));

	FRET (qos_parms_copy_ptr);
	}

/** AAL Parameters allocation and deallocation function	*/ 
ATMC_EXPORT void
ams_aal_parms_destroy (AtmT_AAL_Params * aal_params_ptr)
	{

	/** This procedure deallocates the specified AAL parameters	    **/
	/** data structure.												**/
	FIN (ams_aal_parms_destroy (aal_params_ptr));

	/* Destroy the AAL Parms data structure. */
	ams_mem_free (aal_params_ptr);

	FOUT;
	}

ATMC_EXPORT AtmT_AAL_Params* 
ams_aal_parms_copy (AtmT_AAL_Params * aal_parms_ptr)
	{
	AtmT_AAL_Params*		aal_parms_copy_ptr;

	/** This procedure copies the specified	**/
	/** traffic contract data structure.	**/
	FIN (ams_traffic_contract_copy (aal_params_ptr));

	/* Allocate another AAL Parms data structure. */
	aal_parms_copy_ptr = (AtmT_AAL_Params*) op_prg_mem_copy_create (aal_parms_ptr, sizeof (AtmT_AAL_Params));

	FRET (aal_parms_copy_ptr);
	}

ATMC_EXPORT void
ams_traffic_contract_print (AmsT_Traf_Contract * traf_contract_ptr)
	{
	/** This procedure prints the specified traffic contract's contents.	**/
	FIN (ams_traffic_contract_print (traf_contract_ptr));

	/* If the connection name & description have been specified, print them. */
	if (traf_contract_ptr->connection_name)
		{
		printf ("\tConnection Name:        %s\n", traf_contract_ptr->connection_name);
		}
	if (traf_contract_ptr->connection_description)
		{
		printf ("\tConnection Description: %s\n", traf_contract_ptr->connection_description);
		}
	
	/* Print the contents. */
	printf ("\tCalling PCR (Mbps):     %f\n", traf_contract_ptr->calling_ctd.src_traf_desc.pcr*AMSC_ATM_CELL_SIZE/1000000);
	printf ("\tCalling MCR (Mbps):     %f\n", traf_contract_ptr->calling_ctd.src_traf_desc.mcr*AMSC_ATM_CELL_SIZE/1000000);
	printf ("\tCalling SCR (Mbps):     %f\n", traf_contract_ptr->calling_ctd.src_traf_desc.scr*AMSC_ATM_CELL_SIZE/1000000);
	printf ("\tCalling MBS:            %f\n", traf_contract_ptr->calling_ctd.src_traf_desc.mbs);
	printf ("\tCalling CDV Tolerance:  %f\n", traf_contract_ptr->calling_ctd.cdv_tolerance);
	printf ("\tCalled  PCR (Mbps):     %f\n", traf_contract_ptr->called_ctd.src_traf_desc.pcr*AMSC_ATM_CELL_SIZE/1000000);
	printf ("\tCalled  MCR (Mbps):     %f\n", traf_contract_ptr->called_ctd.src_traf_desc.mcr*AMSC_ATM_CELL_SIZE/1000000);
	printf ("\tCalled  SCR (Mbps):     %f\n", traf_contract_ptr->called_ctd.src_traf_desc.scr*AMSC_ATM_CELL_SIZE/1000000);
	printf ("\tCalled  MBS:            %f\n", traf_contract_ptr->called_ctd.src_traf_desc.mbs);
	printf ("\tCalled  CDV Tolerance:  %f\n", traf_contract_ptr->called_ctd.cdv_tolerance);

	printf ("\tPVC:	                   %d\n", traf_contract_ptr->pvc_connection);

	printf  ("-----------------------------------------\n");

	FOUT;
	}

ATMC_EXPORT void
ams_qos_parameters_print (AmsT_QoS_Parms * req_qos_params_ptr)
    {
    /** This procedure prints the requested QoS Parameters **/
    FIN (ams_qos_params_print(REQ_QOS_params_ptr));
 
    /* Print the contents. */
    printf ("\tCalling ppCDV:       %f\n", req_qos_params_ptr->out_ppCDV);
    printf ("\tCalling maxCTD:      %f\n", req_qos_params_ptr->out_maxCTD);
    printf ("\tCalling CLR:         %f\n", req_qos_params_ptr->out_CLR);
    printf ("\tCalled ppCDV:        %f\n", req_qos_params_ptr->in_ppCDV);
    printf ("\tCalled maxCTD:       %f\n", req_qos_params_ptr->in_maxCTD);
    printf ("\tCalled CLR:          %f\n", req_qos_params_ptr->in_CLR);
 
    FOUT;
    }


/***** Statistics collection. *****/
ATMC_EXPORT void				
ams_stat_data_init (AmsT_Stat_Data * stat_data_ptr)
	{
	/** This procedure intializes the statistics data collection data structure. **/
	FIN (ams_stat_data_init (stat_data_ptr));

	/* Initialize the data structure. */
	stat_data_ptr->sample_sum = 0.0;
	stat_data_ptr->sample_sq_sum = 0.0;
	stat_data_ptr->sample_count = 0.0;
	
	FOUT;
	}


ATMC_EXPORT void				
ams_stat_sample_add (AmsT_Stat_Data * stat_data_ptr, double sample)
	{
	/** This procedure adds a sample to the statistical data. **/
	FIN (ams_stat_sample_add (stat_data_ptr, sample));

	/* Add the sample. */
	stat_data_ptr->sample_sum += sample;
	stat_data_ptr->sample_sq_sum += (sample * sample); 
	stat_data_ptr->sample_count++; 
	
	FOUT;
	}


ATMC_EXPORT double				
ams_stat_mean_obtain (AmsT_Stat_Data * stat_data_ptr)
	{
	double				mean_value;

	/** This procedure returns the mean value. **/
	FIN (ams_stat_mean_obtain (stat_data_ptr));

	/* If the sample count is 0, the mean is undefined. */
	/* Otherwise, it is the sample sum divided by the	*/
	/* sample count.									*/
	if (stat_data_ptr->sample_count == 0.0)
		mean_value = OPC_DBL_INVALID;
	else
		mean_value = stat_data_ptr->sample_sum / stat_data_ptr->sample_count;

	FRET (mean_value);
	}


ATMC_EXPORT double				
ams_stat_variance_obtain (AmsT_Stat_Data * stat_data_ptr)
	{
	double				mean_value;
	double				variance_value;

	/** This procedure returns the variance value. **/
	FIN (ams_stat_variance_obtain (stat_data_ptr));

	/* If the sample count is 0, the variance is undefined. */
	/* Otherwise, it is the computed as the mean of the		*/
	/* squared sample minus the mean squared.				*/
	if (stat_data_ptr->sample_count == 0.0)
		variance_value = OPC_DBL_INVALID;
	else 
		{
		mean_value = stat_data_ptr->sample_sum / stat_data_ptr->sample_count;
		variance_value = (stat_data_ptr->sample_sq_sum / stat_data_ptr->sample_count) - 
			(mean_value * mean_value);
		}

	/* Since very similar sample values may generate round 	*/
	/* off errors that make the variance very close to 0.0,	*/
	/* but negative, check for this condition and set the	*/
	/* variance to 0.0.	 As a sanity check, only set the	*/
	/* variance to 0.0 if it is very close to 0.0.			*/
	if ((variance_value < 0.0) && (variance_value > -1E-12))
		variance_value = 0.0;

	FRET (variance_value);
	}



static void
ams_sup_error (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_sup_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM support code (ams_support.ex.c):",
		msg0, msg1, msg2);

	FOUT;
	}

