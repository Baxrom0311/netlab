/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_gw.ex.c (8141 bytes, dated 2008-01-21). Not our
 * work. Used under the permission recorded in sim/CONTRACT.md. The only change is this header;
 * the C below is byte-for-byte the reference's.
 *
 * It is compiled as C against sim/modules/refport/include/opnet.h and reaches this product's
 * kernel through the extern "C" shims in sim/modules/refport/src/. The five kernel procedures it
 * calls are op_prg_list_create, op_prg_list_size, op_prg_list_access, op_prg_list_remove and
 * op_prg_mem_free, so it is the file that exercises the kernel List end to end -- which is why it
 * was chosen: opnet.h's List is the prg library's PrgT_List and has a real layout, and this is
 * the evidence that the layout works rather than merely compiles.
 */
/**	oms_gw.ex.c								**/

/********************************************/
/*		  Copyright (c) 1987-2008			*/
/*		  by OPNET Technologies, Inc.		*/
/*			(A Delaware Corporation)		*/
/*		7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			  All Rights Reserved.			*/
/********************************************/

/** ----- OPNET Model Support-Graph Walking (OMS-GW) Architectural Overview ------ 	**/
/**																					**/
/** CAPABILITY:																		**/
/** 																				**/
/** Graph-walking subpackage. Used to discover collections of elements in a graph	**/
/** that respond to specified criteria.												**/
/** 																				**/
/** USAGE and REQUIREMENTS:															**/
/** 																				**/
/** GW uses handlers to allow client-specific decisions to be made about how to		**/
/** find neighbors, how to qualify neighbors, and when to terminate the graph		**/
/** traversal.																		**/
/** 																				**/
/** IMPLEMENTATION:																	**/
/** 																				**/

/* Define a symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/**	Includes **/
#include "opnet.h"
#include "oms_gw.h"

OMSC_EXPORT void
oms_gw (void* objptr, 
	OmsT_Gw_Neighbor_Query neighbor_query, 
	OmsT_Gw_Object_Useful_Query object_useful_query, 
   	OmsT_Gw_Collection_Handler	collection_handler, 
	void* collection_state_ptr, 
	OmsT_Gw_Through_Neighbor_Query through_neighbor_query, 
	OmsT_Gw_Dealloc_Handler dealloc_handler)
	{
	int				i;
	Boolean			useful_status;
	Boolean			through_status;
	List*			neighbor_listptr;
	int				neighbor_list_size;
	void*			neighbor_objptr;
	void*			object_ptr;

	/* Given an object 'objptr' in a graph, find other objects in the same graph 	*/
	/* that are of interest. The following handlers are used to explore the graph	*/
	/* and are provided by the client of the gw package. 							*/
	/*																				*/
	/* neighbor_query:			returns a list of neighbor objects in the graph. 	*/
	/* object_useful_query:		determines if a particular object is of interest to	*/
	/* 							be added to the "collection" which is the result of	*/
	/* 							the graph walk. 									*/
	/* through_neighbor_query: 	determines if the walking algorithm should continue	*/
	/* 							to walk through the object to its neighbors or treat*/
	/*							as a dead end. 										*/
	/* collection_state_ptr:	state of the collection, or result of the graph walk*/
	/* 							(assumed to be initialized by client beforehand.)	*/
	/*							the collection is passed to all client procedures,	*/
	/*							so it may also be used to store 'inputs' to the		*/
	/* 							graph walker, not just results. 					*/
	/* collection_handler:		adds data to the collection in a client-specific way*/
	/* dealloc_handler:			handler for destroying an object representing a node*/
	/* 							in the graph. 										*/
	FIN (oms_gw (objptr, neighbor_query, object_useful_query, collection_handler,
		collection_state_ptr, through_neighbor_query, dealloc_handler));

	/* Obtain the neighbors of the object. The GW package assumes that this */
	/* function does not return neighbors that have already been visited. 	*/
	/* Otherwise, cycles may occur. 										*/
	neighbor_listptr = op_prg_list_create ();
	neighbor_query (collection_state_ptr, objptr, neighbor_listptr);

	/* Allow 'useful' neighbors to be added to the collection.						*/
	neighbor_list_size = op_prg_list_size (neighbor_listptr);
	for (i = 0; i < neighbor_list_size; i++)
		{
		/* access the i_th neighbor in the list. 		*/
		neighbor_objptr = op_prg_list_access (neighbor_listptr, i);

		/* If the neighbor should be 'walked' through to discover its neighbors in	*/
		/* turn, then recursively use the 'gw' service to examine the neighbors'	*/
		/* neighbors. acohen: 07/20/98: Do this before we add the object to the 	*/
		/* collection since the through handler may check for the object's presence	*/
		/* in the collection as a criteria for not going through it. 				*/
		through_neighbor_query (collection_state_ptr, neighbor_objptr, &through_status);

		/* Determine if the object is considered useful. */
		object_useful_query (collection_state_ptr, neighbor_objptr, &useful_status);

		/* If it is useful, then use the collection handler to add it. 	*/
		if (useful_status == OPC_TRUE)
			{
			collection_handler (collection_state_ptr, neighbor_objptr);
			}
		
		if (through_status == OPC_TRUE)
			{
			oms_gw (neighbor_objptr, neighbor_query, object_useful_query, 
				collection_handler, collection_state_ptr, 
				through_neighbor_query, dealloc_handler);
			}
		}


	/* Deallocate objects in the neighbor list. 				*/
	while (op_prg_list_size (neighbor_listptr) > 0)
		{
		/* Remove the next neighbor object, and deallocate it. */
		object_ptr = op_prg_list_remove (neighbor_listptr, OPC_LISTPOS_HEAD);
		dealloc_handler (object_ptr);	
		}
	op_prg_mem_free (neighbor_listptr);

	FOUT;
	}

OMSC_EXPORT void
oms_bf_gw (void* objptr, 
	OmsT_Gw_Neighbor_Query neighbor_query, 
	OmsT_Gw_Object_Useful_Query object_useful_query, 
   	OmsT_Gw_Collection_Handler	collection_handler, 
	void* collection_state_ptr, 
	OmsT_Gw_Through_Neighbor_Query PRG_ARG_UNUSED(through_neighbor_query), 
	OmsT_Gw_Dealloc_Handler dealloc_handler)
	{
	int				i;
	Boolean			useful_status;
	List*			neighbor_listptr;
	void*			neighbor_objptr;
	void*			object_ptr;

	/* Given an object 'objptr' in a graph, find other objects in the same graph 	*/
	/* that are of interest. The following handlers are used to explore the graph	*/
	/* and are provided by the client of the gw package. 							*/
	/*																				*/
	/* neighbor_query:			returns a list of neighbor objects in the graph. 	*/
	/* object_useful_query:		determines if a particular object is of interest to	*/
	/* 							be added to the "collection" which is the result of	*/
	/* 							the graph walk. 									*/
	/* through_neighbor_query: 	determines if the walking algorithm should continue	*/
	/* 							to walk through the object to its neighbors or treat*/
	/*							as a dead end. 										*/
	/* collection_state_ptr:	state of the collection, or result of the graph walk*/
	/* 							(assumed to be initialized by client beforehand.)	*/
	/*							the collection is passed to all client procedures,	*/
	/*							so it may also be used to store 'inputs' to the		*/
	/* 							graph walker, not just results. 					*/
	/* collection_handler:		adds data to the collection in a client-specific way*/
	/* dealloc_handler:			handler for destroying an object representing a node*/
	/* 							in the graph. 										*/
	FIN (oms_bf_gw (objptr, neighbor_query, object_useful_query, collection_handler,
		collection_state_ptr, through_neighbor_query, dealloc_handler));

	/* Obtain the neighbors of the object. The GW package assumes that this */
	/* function does not return neighbors that have already been visited. 	*/
	/* Otherwise, cycles may occur. 										*/
	neighbor_listptr = op_prg_list_create ();
	neighbor_query (collection_state_ptr, objptr, neighbor_listptr);

	/* Allow 'useful' neighbors to be added to the collection.	*/
	for (i = 0; i < op_prg_list_size (neighbor_listptr); ++i)
		{
		/* access the i_th neighbor in the list. 				*/
		neighbor_objptr = op_prg_list_access (neighbor_listptr, i);

		/* Determine if the object is considered useful. 		*/
		object_useful_query (collection_state_ptr, neighbor_objptr, &useful_status);

		/* If it is useful, then use the collection handler to add it. 	*/
		if (useful_status == OPC_TRUE)
			{
			collection_handler (collection_state_ptr, neighbor_objptr);
			break;
			}
		else
			{
			/*Add the neighbors of this 'useless' object to the neighbor list.*/
			neighbor_query (collection_state_ptr, neighbor_objptr, neighbor_listptr);
			}
		}

	/* Deallocate objects in the neighbor list. 		*/
	while (op_prg_list_size (neighbor_listptr) > 0)
		{
		/* Remove the next neighbor object, and deallocate it. 	*/
		object_ptr = op_prg_list_remove (neighbor_listptr, OPC_LISTPOS_HEAD);
		dealloc_handler (object_ptr);	
		}
	op_prg_mem_free (neighbor_listptr);

	FOUT;
	}
