/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_ptree.ex.c (98499 bytes, 2888 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1986-2008		*/
/*      by OPNET Technologies, Inc.    	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#include	<opnet.h>
#include	<prg.h>
#include	<prg_mem_funcs.h>
#include 	<string.h>
#include	<ctype.h>
#include	"oms_ptree.h"

/* Disable assert statememts							*/
#define NDEBUG
#include	<assert.h>

/* If this code is being executed outside of a			*/
/* simulation, define op_sim_error function.			*/
#ifndef op_sim_error
#define op_sim_error(code, msg1, msg2)	fprintf (stderr, "%s\n%s\n", msg1, msg2);
#endif

/* Constants.				*/
/* We need to make these positive values because the	*/
/* skip index is stored in an OpT_uInt16.				*/
#define	OMSC_PTREE_SKIP_INDEX_NODE_ROUTE		0xffff
#define	OMSC_PTREE_SKIP_INDEX_INVALID			0xfffe

#define OMSC_PTREE_MAX_ADDR_STR_LEN				256

/* Structure Definitions	*/

/* Structure that represents an entry in the table.		*/
/* Since the address being stored varies in size, it is	*/
/* not explicitly listed as a strucure element. Instead	*/
/* the memory immediately following this structure will	*/
/* always store the address. So memory for this			*/
/* structure is always allocated in blocks of			*/
/* sizeof (OmsT_Ptree_Entry) + x, where x is the address*/
/* length in bytes. To get a pointer to the address,	*/
/* increment the pointer to this structure. e.g.		*/
/* addr_ptr = (OmsT_Ptree_Address) (entry_ptr + 1);		*/
/* where entry_ptr is of type OmsT_Ptree_Entry*.		*/
struct OmsT_Ptree_Entry
	{
	OpT_uInt16				prefix_len;
	void*					src_obj_ptr;
	/* Address. 'hidden' entry. See comment above.		*/
	};

/* Structure representing a 128 bit address.			*/
typedef struct OmsT_Ptree_128bit_Address
	{
	OpT_uInt32				addr[4];
	} OmsT_Ptree_128bit_Address;

EXTERN_C_BEGIN

/* Function to create an OmsT_Ptree_Entry structure of the		*/
/* appropriate size depending on the address length.			*/
typedef OmsT_Ptree_Entry* (* OmsT_Ptree_Entry_Create_Proc) (int addr_len, OmsT_Ptree_Address address,
															int prefix_len, void* src_obj_ptr);
EXTERN_C_END

/* Structure that represents a node in the tree. It		*/
/* might either be an internal node or a leaf.			*/
/* If the skip length is non-zero, the routes element	*/
/* will be a pointer to an array or routes being skipped*/
/* The length of the array will be stored in num_routes.*/
/* Otherwise it will point to the node route (if any).	*/
/* For leaf nodes the children_ptr element will be NIL.	*/
typedef struct OmsT_Ptree_Node
	{
	OpT_uInt16				skip_len;
	OpT_uInt16				num_routes;
	union
		{
		OmsT_Ptree_Entry*	route_ptr;
		OmsT_Ptree_Entry**	route_ptr_array;
		} routes;
	struct OmsT_Ptree_Node*	children_ptr;
	} OmsT_Ptree_Node;

/* Structure that can be used to index an entry in the	*/
/* table.												*/
typedef struct OmsT_Ptree_Node_Stack
	{
	OpT_uInt16				stack_size;
	OpT_uInt16				skip_index;
	OmsT_Ptree_Node**		node_stack;
	} OmsT_Ptree_Node_Stack;

/* Structure representing an entire tree.				*/
struct OmsT_Ptree
	{
	OmsT_Ptree_Node			root;						/* Root node of the tree.				*/
	int						num_entries;				/* Number of entries in the tree.		*/
	int						addr_length;				/* Maximum length of an address.		*/
	OmsT_Ptree_Node_Stack*	curr_entry_index;			/* Pointer to the current entry. Used	*/
														/* for iteration.						*/
	OpT_Boolean				retain_entry_index;			/* Whether we should avoid freeing the	*/
														/* memory to the above structure to		*/
														/* improve performance.					*/
	int						curr_position;				/* Position of the entry pointed to by	*/
														/* curr_entry_index.					*/
	OmsT_Ptree_Entry_Create_Proc	entry_create_proc;	/* Function to create a new entry		*/
														/* structure.							*/
	};

/* Function macros.												*/

/** Minimum of two given values.								**/
#define MIN(_a, _b)											(((_a) < (_b)) ? (_a) : (_b))
/** Add the specified node to the node stack.					**/
#define oms_ptree_node_stack_push(_stack_ptr, _node_ptr)	(_stack_ptr->node_stack [(_stack_ptr->stack_size)++] = _node_ptr)
/** Remove the entry at the top of the stack.					**/
#define oms_ptree_node_stack_pop(_stack_ptr)				(((_stack_ptr)->stack_size == 0) ? PRGC_NIL : (_stack_ptr)->node_stack [--((_stack_ptr)->stack_size)])
/** Return the entry at the top of the stack, but don't remove it*/
#define oms_ptree_node_stack_access(_stack_ptr)				(((_stack_ptr)->stack_size == 0) ? PRGC_NIL : (_stack_ptr)->node_stack [(_stack_ptr)->stack_size - 1])
/** Extract the skip length from the Node structure.			**/
#define oms_ptree_skip_len_get(_node_ptr)					((_node_ptr)->skip_len)
/** Create a 64 bit mask of the specified length.				**/
#define oms_ptree_addr_64bit_mask_from_len(_len)			(((_len) == 0) ? (OpT_uInt64) 0 : ((~((OpT_uInt64) 0)) << (64 - (_len))))
/** Allocate memory for a node array or size 2.					**/
#define oms_ptree_node_mem_alloc()							((OmsT_Ptree_Node*) prg_pmo_alloc (oms_ptree_node_pmh))
/** Allocate memory for an array or routes.						**/
#define oms_ptree_route_ptr_array_mem_alloc(_size)			((OmsT_Ptree_Entry**) prg_cmo_alloc (oms_ptree_route_array_cmh, (_size) * sizeof (OmsT_Ptree_Entry*)))
/** Returns the prefix length of the longest of the routes		**/
/** among the ones stored in a leaf node.						**/
#define oms_ptree_leaf_longest_prefix_len_get(_leaf_pr)		(oms_ptree_leaf_route_get (_leaf_pr)->prefix_len)
/** Returns a pointer to the hidden address field in an			**/
/** OmsT_Ptree_Entry structure.									**/
#define oms_ptree_entry_addr_get(_entry_ptr)				((OmsT_Ptree_Address) ((_entry_ptr) + 1))
/** Wrapper to call the entry create function specified in the	**/
/** patricia tree structure.									**/
#define oms_ptree_entry_create(_tbl_ptr,_addr,_len,_src)	((*((_tbl_ptr)->entry_create_proc)) ((_tbl_ptr)->addr_length,_addr,_len,_src))
/** Returns the minimun cyclic distance between two numbers.	**/
#define oms_ptree_min_cyclic_distance_get(a,b,N)			(((((b)-(a)) + (((N)+1) >> 1) + ((N)+1)) % ((N)+1)) - (((N)+1) >> 1))

/* Internal function declarations.								*/
static void 	oms_ptree_package_init (void);
static int		oms_ptree_longest_common_prefix_count (OpT_uInt32 addr1, OpT_uInt32 addr2, int max_len);
static int		oms_ptree_node_route_add (OmsT_Ptree* table_ptr, OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Address address,
					int prefix_len, void* src_obj_ptr, OpT_Boolean keep_route, OmsT_Ptree_Entry** old_entry_pptr);
static void		oms_ptree_route_to_leaf_node_add (OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Entry* new_entry_ptr);
static void		oms_ptree_skip_route_append (OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Entry* route_ptr);
static int		oms_ptree_skip_route_add (OmsT_Ptree* table_ptr, OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Address address,
					int prefix_len, void* src_obj_ptr, OpT_Boolean keep_route, OmsT_Ptree_Entry** old_entry_pptr);
static int		oms_ptree_node_stack_prune (OmsT_Ptree_Node_Stack* stack_ptr, int max_length);
static void		oms_ptree_skip_routes_split (OmsT_Ptree_Node* parent_ptr, OmsT_Ptree_Node* child_ptr,
					int bitpos);
static int		oms_ptree_addr_bit_get (const OpT_uInt32* address, int bitpos);
static void		oms_ptree_skip_routes_merge (OmsT_Ptree_Node* parent_ptr, const OmsT_Ptree_Node* child_ptr);
static void		oms_ptree_entry_index_increment (OmsT_Ptree_Entry_Index entry_index);
static void		oms_ptree_entry_index_decrement (OmsT_Ptree_Entry_Index entry_index);
static char*	oms_ptree_node_print (OmsT_Ptree_Node* node_ptr, char* node_str);
static int		oms_ptree_leaf_route_set (OmsT_Ptree_Node* leaf_ptr, OmsT_Ptree_Entry* leaf_route_ptr);
static void		oms_ptree_branch (OmsT_Ptree* table_ptr, OmsT_Ptree_Node* curr_node_ptr, int bitpos,
					int match_len, OmsT_Ptree_Address address, int prefix_len, void* src_obj_ptr,
					OpT_Boolean keep_route, OmsT_Ptree_Entry** old_entry_pptr, OmsT_Ptree_Node_Stack* entry_index);
static void		oms_ptree_entry_index_init (OmsT_Ptree_Node_Stack* node_stack_ptr);
static void		oms_ptree_node_destroy (OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Entry_Src_Obj_Free_Proc destroy_proc,
					void* state_ptr);
static void		oms_ptree_address_print (char* addr_str, OmsT_Ptree_Address address, int addr_length, int mask_len);


static OpT_Boolean				oms_ptree_bits_equal (const OpT_uInt32* address1, const OpT_uInt32* address2,
									int len, int* match_len_ptr);
static OpT_Boolean				oms_ptree_node_entry_exists (const OmsT_Ptree_Node* node_ptr,
									const OmsT_Ptree_Address address, int prefix_len, OpT_uInt16* skip_index_ptr);
static OmsT_Ptree_Entry*		oms_ptree_leaf_route_get (OmsT_Ptree_Node* leaf_ptr);
static OmsT_Ptree_Entry*		oms_ptree_longest_route_get (OmsT_Ptree_Node_Stack* entry_index, int max_len);
static OmsT_Ptree_Entry*		oms_ptree_leaf_node_remove (OmsT_Ptree* table_ptr, OmsT_Ptree_Entry_Index entry_index);
static OmsT_Ptree_Entry*		oms_ptree_intermediate_route_remove (OmsT_Ptree_Node* node_ptr, int skip_index);
static OmsT_Ptree_Entry_Index	oms_ptree_entry_index_get (OmsT_Ptree* table_ptr);
EXTERN_C_BEGIN

static OmsT_Ptree_Entry*	oms_ptree_32bit_entry_create (int addr_len, OmsT_Ptree_Address address,
								int prefix_len, void* src_obj_ptr);
static OmsT_Ptree_Entry*	oms_ptree_128bit_entry_create (int addr_len, OmsT_Ptree_Address address,
								int prefix_len, void* src_obj_ptr);
static OmsT_Ptree_Entry*	oms_ptree_generic_entry_create (int addr_len, OmsT_Ptree_Address address,
								int prefix_len, void* src_obj_ptr);
EXTERN_C_END

/* The following functions are to be used for debugging only.	*/
/* Unless the OMSD_PTREE_DEBUG macro is set, make them no-ops	*/
#ifdef OMSD_PTREE_DEBUG
static OpT_Boolean	oms_ptree_node_verify (OmsT_Ptree_Node* node_ptr, int length_so_far);
OpT_Boolean			oms_ptree_verify (OmsT_Ptree* ptree_ptr);
#else
#define 			oms_ptree_verify(_ptree_ptr)
#endif

/* Global variables.											*/

/* Pool memory object handles.									*/
static Pmohandle			oms_ptree_pmh;
static Pmohandle			oms_ptree_node_pmh;
static Pmohandle			oms_ptree_stack_pmh;
static Pmohandle			oms_ptree_32bit_entry_pmh;
static Pmohandle			oms_ptree_128bit_entry_pmh;
static Cmohandle			oms_ptree_generic_entry_cmh;
static Cmohandle			oms_ptree_node_array_cmh;
static Cmohandle			oms_ptree_route_array_cmh;

/* Array to store 32 bit masks of different lengths.			*/
static OpT_uInt32			oms_ptree_32_bit_masks [33];

/* Internal function definitions.								*/

static void
oms_ptree_package_init (void)
	{
	static OpT_Boolean initialization_complete = OPC_FALSE;
	int						i;

	/** Initialize the global variables.								**/

	FIN (oms_ptree_package_init (void));

	/* Perform initialization only if has not been done already.		*/
	if (initialization_complete)
		{
		FOUT;
		}

	/* Set the flag that indicates that initialization is complete.		*/
	initialization_complete = OPC_TRUE;

	/* Define the Pool memory objects.									*/
	oms_ptree_pmh		= prg_pmo_define ("OMS Patricia Trees", 		sizeof (OmsT_Ptree),			16);
	oms_ptree_node_pmh	= prg_pmo_define ("OMS Patricia Tree Nodes",	2 * sizeof (OmsT_Ptree_Node),	128);
	oms_ptree_stack_pmh	= prg_pmo_define ("OMS Patricia Tree Index",	sizeof (OmsT_Ptree_Node_Stack),	16);

	/* Length specific entry Pool memory objects.						*/
	oms_ptree_32bit_entry_pmh	= prg_pmo_define ("OMS Patricia Tree 32 bit entries",	sizeof (OmsT_Ptree_Entry) + 4,	256);
	oms_ptree_128bit_entry_pmh	= prg_pmo_define ("OMS Patricia Tree 128 bit entries",	sizeof (OmsT_Ptree_Entry) + 16,	128);

	/* Categorized memory handle for entry objects w/ non-standard		*/
	/* address lengths.													*/
	oms_ptree_generic_entry_cmh	= prg_cmo_define ("OMS Patricia Tree non-standard entries");

	/* Define Categorized memory handles.								*/
	oms_ptree_node_array_cmh	= prg_cmo_define ("OMS Patricia Tree Node Arrays");
	oms_ptree_route_array_cmh	= prg_cmo_define ("OMS Patricia Tree Route Arrays");

	/* Array of 32bit masks of various lengths.							*/
	oms_ptree_32_bit_masks [0] = 0;
	for (i = 1; i <= 32; i++)
		{
		oms_ptree_32_bit_masks [i] = ((OpT_uInt32) 0xffffffff) << (32 - i);
		}

	FOUT;
	}

static OpT_Boolean
oms_ptree_bits_equal (const OpT_uInt32* address1, const OpT_uInt32* address2,
	int len, int* match_len_ptr)
	{
	int					i;
	int					num_32bit_fields;
	OpT_uInt32			mask;

	/* Checks whether the first 'n' bits of two addresses are equal		*/
	FIN (oms_ptree_bits_equal (address1, address2, len, match_len_ptr));

	/* Find out how many complete 32 bit chunks are there in the given	*/
	/* length. Shifting the length to the right by 5 is an efficient	*/
	/* way of dividing by 32.											*/
	num_32bit_fields = len >> 5;

	/* Start off comparing the addresses in 32 bit chunks until we find	*/
	/* a difference.													*/
	for (i = 0; i < num_32bit_fields; i++)
		{
		if (address1 [i] != address2[i])
			{
			/* We found a piece that does not match. Now we need to find*/
			/* out exactly how many bits in this piece actually match.	*/
			/* Do this only if the match length is requested.			*/
			if (PRGC_NIL != match_len_ptr)
				{
				*match_len_ptr = oms_ptree_longest_common_prefix_count
									(address1 [i], address2[i], 32);

				/* Add the lengths of the full fields that actually		*/
				/* matched to the match length. Shifting to the left by	*/
				/* 5 is a efficient way of multiplying by 32.			*/
				(*match_len_ptr) += (i << 5);
				}

			/* We need to return false to indicate the addresses did	*/
			/* not match completely.									*/
			FRET (OPC_FALSE);
			}
		}

	/* If we are here it means that all the complete 32 bit chunks		*/
	/* matched. Now we need to compare the remaining bits.				*/
	/* We need to do a length modulo 32 to find out the number of		*/
	/* remaining bits. Just mask the length with a 5 bit mask (0x1F) to	*/
	/* perform this operation efficiently.								*/
	/* Create a mask of the appropriate length.							*/
	mask = oms_ptree_32_bit_masks [len & 0x1F];

	/* Compare the remaining bits (if any).								*/
	if ((mask != 0) && ((address1 [num_32bit_fields] & mask) != (address2 [num_32bit_fields] & mask)))
		{
		/* There is mismatch. Count the number of bits that actually	*/
		/* match if the match length is requested.						*/
		if (PRGC_NIL != match_len_ptr)
			{
			*match_len_ptr = oms_ptree_longest_common_prefix_count
				(address1 [num_32bit_fields] & mask, address2 [num_32bit_fields] & mask, len & 0x1F);

			/* Add the lengths of the full fields that actually matched	*/
			/* to the match length.										*/
			(*match_len_ptr) += (num_32bit_fields << 5);
			}

		/* We need to return false to indicate the addresses did not	*/
		/* match completely.											*/
		FRET (OPC_FALSE);
		}
	else
		{
		/* The addresses matched completely. Return true.				*/
		FRET (OPC_TRUE);
		}
	}

static int
oms_ptree_longest_common_prefix_count (OpT_uInt32 addr1, OpT_uInt32 addr2, int max_len)
	{
	int				low, high, mid;

	/** Counts longest common prefix for two given 32 bit addresses.	**/
	FIN (oms_ptree_longest_common_prefix_count (addr1, addr2, max_len));

	/* Do a binary search.												*/

	/* The minimum possible match length is 0.							*/
	low = 0;

	/* max_len is the number of bits we need to compare. This function	*/
	/* will be called only if the addresses are not equal until this	*/
	/* length. So the maximum possible length is max_len - 1.			*/
	high = max_len - 1;

	while (high > low)
		{
		mid = (high + low) >> 1;
		/* Check if the bits are the same until mid.					*/
		if ((addr1 & oms_ptree_32_bit_masks [mid]) != (addr2 & oms_ptree_32_bit_masks [mid]))
			{
			/* The match length is less than mid.						*/
			high = mid - 1;
			continue;
			}
		/* Try mid + 1.													*/
		else if ((addr1 & oms_ptree_32_bit_masks [mid + 1]) == (addr2 & oms_ptree_32_bit_masks [mid + 1]))
			{
			/* The match length is at least mid + 1.					*/
			low = mid + 1;
			continue;
			}
		else
			{
			FRET (mid);
			}
		}

	/* If we are here it means that high == low. Return either high or	*/
	/* low. Note that we should not return mid because we would not have*/
	/* updated mid after the last loop.									*/
	FRET (low);
	}

static int
oms_ptree_node_route_add (OmsT_Ptree* table_ptr, OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Address address,
	int prefix_len, void* src_obj_ptr, OpT_Boolean keep_route, OmsT_Ptree_Entry** old_entry_pptr)
	{
	int					skip_index;
	OmsT_Ptree_Entry*	new_route_ptr;

	/** Add the given route to an existing node in the tree. 			**/
	/** If this is a leaf node, some special processing is required.	**/
	/** If the new entry is longer than the existing entry, the new 	**/
	/** entry will become the leaf route. The existing leaf route will 	**/
	/** be added to the array or skipped routes.						**/
	/** If the existing entry is longer, the new route will be added to	**/
	/** the array of skipped routes.									**/
	/** If the routes are the same, the behavior depends on the options	**/
	/** specified.														**/
	/** This function return the skip index of the new route.			**/

	FIN (oms_ptree_node_route_add (node_ptr, address, prefix_len, ...));

	/* If the node is a leaf it is possible that the new prefix length	*/
	/* is longer than the existing route. In that case, the new route	*/
	/* will become the leaf route and the existing route will be added	*/
	/* to the skipped routes.											*/
	if ((PRGC_NIL == node_ptr->children_ptr) &&
		(prefix_len > oms_ptree_leaf_longest_prefix_len_get (node_ptr)))
		{
		/* The new route is longer.										*/
		new_route_ptr = oms_ptree_entry_create (table_ptr, address, prefix_len, src_obj_ptr);

		/* If the node does not have any skipped bits currently, we 	*/
		/* need to create a new skipped route array.					*/
		if (0 == node_ptr->skip_len)
			{
			oms_ptree_route_to_leaf_node_add (node_ptr, new_route_ptr);
			}
		else
			{
			/* The node already has some skipped bits. Just add the new	*/
			/* the new route as the last entry in the array of skipped	*/
			/* routes.													*/
			oms_ptree_skip_route_append (node_ptr, new_route_ptr);
			}

		/* Either way the new route will be the last entry in the		*/
		/* skipped route array. Set the skip index appropriately.		*/
		skip_index = node_ptr->num_routes - 1;

		/* Since this was not a replacement, set the old entry ptr to	*/
		/* NIL.															*/
		*old_entry_pptr = PRGC_NIL;
		}
	else
		{
		/* Add the new route to the list of skipped routes.				*/
		skip_index = oms_ptree_skip_route_add (table_ptr, node_ptr, address, prefix_len,
						src_obj_ptr, keep_route, old_entry_pptr);
		}

	/* Return the skip index of the new route.							*/
	FRET (skip_index);
	}

static void
oms_ptree_skip_route_append (OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Entry* route_ptr)
	{
	OmsT_Ptree_Entry**		new_route_array;

	/** Append the given route to the end of the list of skipped routes	**/
	/** of a node.														**/

	FIN (oms_ptree_skip_route_append (node_ptr, route_ptr));

	/* Make sure that we are dealing with leaf node w/ at least one skip*/
	/* route.															*/
	assert ((PRGC_NIL == node_ptr->children_ptr) && (node_ptr->skip_len > 0) &&(node_ptr->num_routes > 0));

	/* Update the skip length of the node.								*/
	node_ptr->skip_len += (route_ptr->prefix_len -
		node_ptr->routes.route_ptr_array[node_ptr->num_routes - 1]->prefix_len);

	/* Allocate enough memory for the new node array.					*/
	new_route_array = oms_ptree_route_ptr_array_mem_alloc (node_ptr->num_routes + 1);

	/* Copy the existing routes into the new array.						*/
	prg_mem_copy (node_ptr->routes.route_ptr_array, new_route_array,
		node_ptr->num_routes * sizeof (OmsT_Ptree_Entry*));

	/* Free the memory allocated to the old array.						*/
	prg_mem_free (node_ptr->routes.route_ptr_array);

	/* Store the route at the end of the array.							*/
	new_route_array [node_ptr->num_routes] = route_ptr;

	/* Store the new array in the node structure.						*/
	node_ptr->routes.route_ptr_array = new_route_array;

	/* Increment the number of routes.									*/
	++(node_ptr->num_routes);

	FOUT;
	}

static void
oms_ptree_route_to_leaf_node_add (OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Entry* new_entry_ptr)
	{
	OmsT_Ptree_Entry*		existing_entry_ptr;

	/** An existing leaf node does not have any skipped bits. We now	**/
	/** want to add a longer route to this node.						**/

	FIN (oms_ptree_route_to_leaf_node_add (node_ptr, route_ptr));

	/* making sure we are dealing with a leaf routes without any skip	*/
	assert ((PRGC_NIL == node_ptr->children_ptr) && (0 == node_ptr->skip_len) && (1 == node_ptr->num_routes));

	/* Store the existing entry in a local variable.					*/
	existing_entry_ptr = node_ptr->routes.route_ptr;
	
	/* We need to create a skip route array of size 2 to hold the		*/
	/* existing entry and the new entry.								*/
	node_ptr->routes.route_ptr_array = oms_ptree_route_ptr_array_mem_alloc (2);

	/* The existing entry will be the first entry.						*/
	node_ptr->routes.route_ptr_array[0] = existing_entry_ptr;
	node_ptr->routes.route_ptr_array[1] = new_entry_ptr;

	/* The number of routes is now 2.									*/
	node_ptr->num_routes = 2;

	/* Set the skip length also appropriately.							*/
	node_ptr->skip_len = (new_entry_ptr->prefix_len - existing_entry_ptr->prefix_len);

	FOUT;
	}
	
static int
oms_ptree_skip_route_add (OmsT_Ptree* table_ptr, OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Address address,
	int prefix_len, void* src_obj_ptr, OpT_Boolean keep_route, OmsT_Ptree_Entry** old_entry_pptr)
	{
	OmsT_Ptree_Entry**		new_route_array;
	int						i;

	/** Insert the given route at the appropriate position in the array	**/
	/** of skipped routes.												**/
	
	FIN (oms_ptree_skip_route_add (table_ptr, node_ptr, address, ...));

	/* If there are no bits being skipped in the node then we just need	*/
	/* need to set the new route as the node route if there isn't one	*/
	/* already. If there is an existing route, the behavior depends on	*/
	/* whether or not the overwrite option is enabled.					*/
	if (node_ptr->skip_len == 0)
		{
		/* If there is no existing route create one and store it.		*/
		if (0 == node_ptr->num_routes)
			{
			node_ptr->routes.route_ptr = oms_ptree_entry_create (table_ptr, address, prefix_len, src_obj_ptr);

			/* Set the number of routes to 1.							*/
			node_ptr->num_routes = 1;

			/* There was no old route. So set the old entry_ptr to NIL	*/
			*old_entry_pptr = PRGC_NIL;
			}
		else
			{
			/* There is an existing route. Unless the 'KEEP ROUTE'		*/
			/* option is specified. replace the the existing route.		*/

			/* First store the existing entry in the old_entry_pptr.	*/
			*old_entry_pptr = node_ptr->routes.route_ptr;
			if (! keep_route)
				{
				node_ptr->routes.route_ptr = oms_ptree_entry_create (table_ptr, address, prefix_len, src_obj_ptr);
				}
			}

		/* The skip index is the node route itself.						*/
		FRET (OMSC_PTREE_SKIP_INDEX_NODE_ROUTE);
		}

	/* We need to add the route to the skipped route array.				*/
	/* Allocate enough memory for the new node array.					*/
	new_route_array = oms_ptree_route_ptr_array_mem_alloc (node_ptr->num_routes + 1);

	/* If there are any existing routes we need to find out where to 	*/
	/* insert the new entry. No need to try to do a binary search here	*/
	/* because this array will not have many elements.					*/
	if (node_ptr->num_routes)
		{
		for (i = 0; i < node_ptr->num_routes; i++)
			{
			/* If we find an entry with a longer prefix than the one	*/
			/* we are trying to add, we can stop.						*/
			if (node_ptr->routes.route_ptr_array[i]->prefix_len > prefix_len)
				{
				/* Stop searching.										*/
				break;
				}
			else if (node_ptr->routes.route_ptr_array[i]->prefix_len == prefix_len)
				{
				/* The prefix lengths are equal. Check the keep route	*/
				/* flag to decide what to do.							*/
				/* First store the existing entry in the old_entry_pptr.	*/
				*old_entry_pptr = node_ptr->routes.route_ptr_array[i];
				if (! keep_route)
					{
					node_ptr->routes.route_ptr_array[i]->src_obj_ptr = src_obj_ptr;
					}

				/* Free the memory allocated to the new array.			*/
				prg_mem_free (new_route_array);

				/* Return the skip index.								*/
				FRET (i);
				}

			/* Move this element to the new array.						*/
			new_route_array[i] = node_ptr->routes.route_ptr_array[i];
			}

		/* We did not find an existing entry.							*/
		*old_entry_pptr = PRGC_NIL;

		/* i will now point to the index at which the route should be	*/
		/* inserted.													*/
		new_route_array [i] = oms_ptree_entry_create (table_ptr, address, prefix_len, src_obj_ptr);

		/* Copy the remaining elements also into the new array.			*/
		if (i < node_ptr->num_routes)
			{
			prg_mem_copy (node_ptr->routes.route_ptr_array + i, new_route_array + i + 1,
				(node_ptr->num_routes - i) * sizeof (OmsT_Ptree_Entry*));
			}

		/* Free the memory allocated to the existing array.				*/
		prg_mem_free (node_ptr->routes.route_ptr_array);
		}
	else
		{
		/* There are no existing routes. Just store the new route as	*/
		/* first element in the array.									*/
		*old_entry_pptr = PRGC_NIL;
		new_route_array [0] = oms_ptree_entry_create (table_ptr, address, prefix_len, src_obj_ptr);

		/* Store the index of the new route.							*/
		i = 0;
		}

	/* Store the new route array in the node.							*/
	node_ptr->routes.route_ptr_array = new_route_array;

	/* Increment the number of routes in the array.						*/
	++(node_ptr->num_routes);

	/* Return the index at which the route was inserted.				*/
	FRET (i);
	}

static int
oms_ptree_node_stack_prune (OmsT_Ptree_Node_Stack* stack_ptr, int max_length)
	{
	int				end_bitpos = -1;
	int				start_bitpos = 0;
	int				i;

	/** Remove all nodes from the stack that are longer than the given	**/
	/** length from the stack. The return value is the bit position of	**/
	/** the node at the top of the stack.								**/

	FIN (oms_ptree_node_stack_prune (stack_ptr, max_length));

	/* Go through the stack keeping track of the current bit position	*/
	for (i = 0; i < stack_ptr->stack_size; i++)
		{
		/* The starting bit position of this node is one more than the	*/
		/* ending bit position of the parent.							*/
		start_bitpos = end_bitpos + 1;

		/* Add the skip length to the starting bit position to obtain	*/
		/* the ending bit position.										*/
		end_bitpos = stack_ptr->node_stack[i]->skip_len + start_bitpos;

		/* Check if we have covered enough bits. 						*/
		if (max_length <= end_bitpos)
			{
			/* Remove all the remaining nodes from the stack.			*/
			stack_ptr->stack_size = i + 1;

			/* break out of the loop.									*/
			break;
			}
		}

	/* Return the starting bit positon of the last node considered.		*/
	FRET (start_bitpos);
	}

static void
oms_ptree_branch (OmsT_Ptree* table_ptr, OmsT_Ptree_Node* curr_node_ptr, int bitpos, int match_len,
	OmsT_Ptree_Address address, int prefix_len, void* src_obj_ptr, OpT_Boolean keep_route,
	OmsT_Ptree_Entry** old_entry_pptr, OmsT_Ptree_Node_Stack* entry_index)
	{
	OmsT_Ptree_Node			temp_node, *leaf_ptr, *new_child_ptr;

	/** A new route is being inserted into the table and it is neither	**/
	/** a less specified route of an exising entry nor a more specific	**/
	/** route of a leaf route. So we need to create a new branch in the	**/
	/** tree.															**/

	FIN (oms_ptree_branch (curr_node_ptr, bitpos, match_len, ...));

	/* match_len is the number of initial bits that the new route has	*/
	/* in common with routes in this node. If this value is same as the	*/
	/* prefix length, it means that we do not have to branch. We just	*/
	/* need to make this a skip route.									*/
	if (prefix_len == match_len)
		{
		entry_index->skip_index = oms_ptree_skip_route_add (table_ptr, curr_node_ptr,
			address, prefix_len, src_obj_ptr, keep_route, old_entry_pptr);

		FOUT;
		}

	/* Two new nodes will be created because of the branching. The		*/
	/* node will be parent of the two new nodes. One of the children	*/
	/* will be a leaf node with the new route. The other child will be	*/
	/* parent of the original node's children.							*/
	
	/* Store the current node in a temporary variable.					*/
	temp_node = *curr_node_ptr;

	/* bitpos is the index of the bit at the start of this node and		*/
	/* max length is the longest common prefix of the new route. Set the*/
	/* skip length of the current node.									*/
	curr_node_ptr->skip_len = match_len - bitpos;

	/* Allocate enough memory for the child nodes.						*/
	curr_node_ptr->children_ptr = oms_ptree_node_mem_alloc ();

	/* The first differing bit will decide which is the left child and	*/
	/* which is right. Since match_len bits match, the bit at index		*/
	/* match_len is the first differing bit.							*/
	if (oms_ptree_addr_bit_get ((OpT_uInt32*) address, match_len))
		{
		/* The new leaf is at positon 1 (right).						*/
		leaf_ptr = curr_node_ptr->children_ptr + 1;
		new_child_ptr = curr_node_ptr->children_ptr;
		}
	else
		{
		leaf_ptr = curr_node_ptr->children_ptr;
		new_child_ptr = curr_node_ptr->children_ptr + 1;
		}

	/* Set the attributes of the leaf.									*/
	leaf_ptr->skip_len = prefix_len - (match_len + 1);
	leaf_ptr->children_ptr = PRGC_NIL;

	/* Create a route structure to be stored in the leaf node.			*/
	entry_index->skip_index = oms_ptree_leaf_route_set (leaf_ptr,
		oms_ptree_entry_create (table_ptr, address, prefix_len, src_obj_ptr));

	/* Set the attributes of the other child.							*/
	new_child_ptr->skip_len = temp_node.skip_len - (curr_node_ptr->skip_len + 1);
	new_child_ptr->children_ptr = temp_node.children_ptr;

	/* The skipped routes of the original node will be split between	*/
	/* the parent and the new child.									*/
	oms_ptree_skip_routes_split (curr_node_ptr, new_child_ptr, bitpos);

	/* There was no existing entry. Set old entry ptr to NIL.			*/
	*old_entry_pptr = PRGC_NIL;

	/* Push the leaf containing the new route into the stack.			*/
	oms_ptree_node_stack_push (entry_index, leaf_ptr);

	FOUT;
	}

static void
oms_ptree_skip_routes_split (OmsT_Ptree_Node* parent_ptr, OmsT_Ptree_Node* child_ptr,
	int bitpos)
	{
	int					i;
	int					max_parent_len;
	OmsT_Ptree_Entry*	temp_route_ptr;

	/** Splits the array of skipped routes between the parent node and	**/
	/** the child.														**/
	FIN (oms_ptree_skip_routes_split (parent_ptr, child_ptr, bitpos));

	/* If the parent did not have any skipped routes to begin with, we	*/
	/* don't have to do anything.										*/
	if (0 == parent_ptr->num_routes)
		{
		FOUT;
		}

	/* Find out the longest prefix length of the route that will remain	*/
	/* in the parent.													*/
	max_parent_len = bitpos + parent_ptr->skip_len;

	/* All routes longer than this are going to go to the child. Find	*/
	/* out how many such routes are there.								*/
	child_ptr->num_routes = 0;
	for (i = parent_ptr->num_routes - 1; i >= 0; i--)
		{
		/* If the current entry is longer thatn max_parent_len, 		*/
		/* increment the number of child routes. Otherwise break out	*/
		/* of the loop.													*/
		if (parent_ptr->routes.route_ptr_array[i]->prefix_len > max_parent_len)
			{
			++(child_ptr->num_routes);
			}
		else
			{
			/* The rest of the routes can only be shorter. stop.		*/
			break;
			}
		}

	/* If there are any routes to be moved to the child, do so.			*/
	if (0 != child_ptr->num_routes)
		{
		/* If the skip length of child is 0, number of child routes 	*/
		/* will be 1 and the only route will be the node route.			*/
		if (0 == child_ptr->skip_len)
			{
			child_ptr->routes.route_ptr = parent_ptr->routes.route_ptr_array[parent_ptr->num_routes - 1];

			/* Decrement the number of routes in the parent.			*/
			--(parent_ptr->num_routes);

			/* If the number of routes in the parent is now 0, free the	*/
			/* memory allocated to the array of routes.					*/
			if (0 == parent_ptr->num_routes)
				{
				prg_mem_free (parent_ptr->routes.route_ptr_array);
				parent_ptr->routes.route_ptr_array = PRGC_NIL;
				}
			}
		else
			{
			/* Update the number of routes in the parent.				*/
			parent_ptr->num_routes -= child_ptr->num_routes;

			/* If there are no more routes in the parent. Reuse the		*/
			/* array.													*/
			if (0 == parent_ptr->num_routes)
				{
				child_ptr->routes.route_ptr_array = parent_ptr->routes.route_ptr_array;
				parent_ptr->routes.route_ptr_array = PRGC_NIL;
				}
			else
				{
				/* Allocate enough memory to hold child's skip routes.	*/
				child_ptr->routes.route_ptr_array = oms_ptree_route_ptr_array_mem_alloc (child_ptr->num_routes);

				/* Move the routes.										*/
				prg_mem_copy (parent_ptr->routes.route_ptr_array + parent_ptr->num_routes,
							  child_ptr->routes.route_ptr_array,
							  child_ptr->num_routes * sizeof (OmsT_Ptree_Node*));
				}
			}
		}

	/* There is one final thing to be done. If the number of skipped	*/
	/* bits in the parent is 0 and it has one route, we need to make	*/
	/* that route the node route rather than leaving it in the array.	*/
	if (0 == parent_ptr->skip_len)
		{
		/* The number of routes has to be 1 or 0.						*/
		assert (parent_ptr->num_routes < 2);
		if (parent_ptr->num_routes > 0)
			{
			temp_route_ptr = parent_ptr->routes.route_ptr_array[0];
			prg_mem_free (parent_ptr->routes.route_ptr_array);
			parent_ptr->routes.route_ptr = temp_route_ptr;
			}
		else
			{
			/* There are no routes in the parent. Set the node route to	*/
			/* NIL.														*/
			parent_ptr->routes.route_ptr = PRGC_NIL;
			}
		}

	FOUT;
	}

static int
oms_ptree_addr_bit_get (const OpT_uInt32* address, int bitpos)
	{
	/** Returns the the bit at the specified position in the address	**/
	/** The return value will either be 0 if the bit is not set or 1 if	**/
	/** it set. Note that the bit position is from the left. i.e for a	**/
	/** 32 bit address, a bitpos of 0 indicates the most significant bit**/
	FIN (oms_ptree_addr_bit_get (address, bitpos));

	/* bitpos / 32 (bitpos >> 5) will give the index of the 32 bit chunk*/
	/* that contains the bit we are interested in. Mask this value with */
	/* an integer with only one bit set, the one at bitpos % 32			*/
	/* (bitpos & 0x0000001F) from the left. We now have a number with 	*/
	/* just this bit value. Shift this number to the right by			*/
	/* 31 - bitpos % 32 to make it 0 (bit not set) or 1 (bit is set).	*/
	FRET ((address [bitpos >> 5] & (((OpT_uInt32) 0x80000000) >> (bitpos & 0x1F))) >> (31 - (bitpos & 0x1F)));
	}

static OmsT_Ptree_Entry*
oms_ptree_32bit_entry_create (int PRG_ARG_UNUSED (addr_len), OmsT_Ptree_Address address, int prefix_len, void* src_obj_ptr)
	{
	OmsT_Ptree_Entry*		new_entry_ptr;

	/** Creates a new OmsT_Ptree_Entry structure for a 32 bit address	**/

	FIN (oms_ptree_32bit_entry_create (address, prefix_len, src_obj_ptr));

	/* Allocate enough memory.											*/
	new_entry_ptr = (OmsT_Ptree_Entry*) prg_pmo_alloc (oms_ptree_32bit_entry_pmh);

	/* Set the attributes of the route.									*/
	new_entry_ptr->prefix_len = prefix_len;
	new_entry_ptr->src_obj_ptr = src_obj_ptr;

	/* The address needs to be stored in the 32 bits immediately		*/
	/* following the memory allocated to the strucure itself.			*/
	*((OpT_uInt32*) (new_entry_ptr + 1)) = *((OpT_uInt32*) address);

	FRET (new_entry_ptr);
	}

static OmsT_Ptree_Entry*
oms_ptree_128bit_entry_create (int PRG_ARG_UNUSED (addr_len), OmsT_Ptree_Address address, int prefix_len, void* src_obj_ptr)
	{
	OmsT_Ptree_Entry*		new_entry_ptr;

	/** Creates a new OmsT_Ptree_Entry structure for a 64 bit address	**/

	FIN (oms_ptree_128bit_entry_create (address, prefix_len, src_obj_ptr));

	/* Allocate enough memory.											*/
	new_entry_ptr = (OmsT_Ptree_Entry*) prg_pmo_alloc (oms_ptree_128bit_entry_pmh);

	/* Set the attributes of the route.									*/
	new_entry_ptr->prefix_len = prefix_len;
	new_entry_ptr->src_obj_ptr = src_obj_ptr;

	/* The address needs to be stored in the 64 bits immediately		*/
	/* following the memory allocated to the strucure itself.			*/
	*((OmsT_Ptree_128bit_Address*) (new_entry_ptr + 1)) = *((OmsT_Ptree_128bit_Address*) address);

	FRET (new_entry_ptr);
	}

static OmsT_Ptree_Entry*
oms_ptree_generic_entry_create (int addr_len, OmsT_Ptree_Address address, int prefix_len, void* src_obj_ptr)
	{
	OmsT_Ptree_Entry*		new_entry_ptr;

	/** Creates a new OmsT_Ptree_Entry structure for a 64 bit address	**/

	FIN (oms_ptree_generic_entry_create (address, prefix_len, src_obj_ptr));

	/* Allocate enough memory.											*/
	new_entry_ptr = (OmsT_Ptree_Entry*) prg_cmo_alloc
		(oms_ptree_generic_entry_cmh, sizeof (OmsT_Ptree_Entry) + (addr_len >> 3));

	/* Set the attributes of the route.									*/
	new_entry_ptr->prefix_len = prefix_len;
	new_entry_ptr->src_obj_ptr = src_obj_ptr;

	/* The address needs to be stored in the bits immediately			*/
	/* following the memory allocated to the strucure itself.			*/
	prg_mem_copy (address, new_entry_ptr + 1, addr_len >> 3);

	FRET (new_entry_ptr);
	}

static OmsT_Ptree_Entry*
oms_ptree_longest_route_get (OmsT_Ptree_Node_Stack* entry_stack_ptr, int max_len)
	{
	OmsT_Ptree_Entry*	longest_route_ptr = PRGC_NIL;
	int					i, j, stack_size;
	int					bitpos = 0;
	OmsT_Ptree_Node*	ith_node_ptr;

	/** Return the route with the longest prefix whose prefix length	**/
	/** is less than the specified maximum length.						**/

	FIN (oms_ptree_longest_route_get (entry_stack_ptr, max_len));

	/* Start from the bottom of the stack and move up keeping track of	*/
	/* the best route.													*/
	stack_size = entry_stack_ptr->stack_size;
	for (i = 0; i < stack_size; i++)
		{
		ith_node_ptr = entry_stack_ptr->node_stack[i];
		if (ith_node_ptr->num_routes)
			{
			/* This node has at least one route. Pick that route		*/
			/* provided that its prefix length is less than max_len.	*/

			/* If the node does not have any skipped bits, use the		*/
			/* node route.												*/
			if (0 == ith_node_ptr->skip_len)
				{
				longest_route_ptr = ith_node_ptr->routes.route_ptr;
				}
			else
				{
				/* Pick the best route from among the skipped routes.	*/
				/* If even the longest route meets the max_len condition*/
				/* pick the longest one directly.						*/
				if (bitpos + ith_node_ptr->skip_len <= max_len)
					{
					/* Just pick the longest route.						*/
					longest_route_ptr = ith_node_ptr->routes.route_ptr_array[ith_node_ptr->num_routes - 1];
					}
				else
					{
					/* Loop through the array and pick the longest route*/
					/* that meets the max_len condition.				*/
					for (j = 0; j < ith_node_ptr->num_routes; j++)
						{
						if (ith_node_ptr->routes.route_ptr_array[j]->prefix_len <= max_len)
							{
							longest_route_ptr = ith_node_ptr->routes.route_ptr_array[j];
							}
						else
							{
							/* The remaining routes can only be longer.	*/
							break;
							}
						}
					}
				}
			}
		/* Increment the bitpos value.									*/
		bitpos += (ith_node_ptr->skip_len + 1);

		/* All remaining routes will be longer than bitpos. Stop if		*/
		/* none of them can meet the max_len condition.					*/
		if (bitpos > max_len)
			{
			break;
			}
		}

	/* Return the best route.											*/
	FRET (longest_route_ptr);
	}

static OmsT_Ptree_Entry*
oms_ptree_leaf_route_get (OmsT_Ptree_Node* leaf_ptr)
	{
	/** Returns the  longest of the routes among the ones stored in a	**/
	/** leaf node.														**/

	FIN (oms_ptree_leaf_route_get (leaf_ptr));

	/* If there are no skipped bits, return the leaf route				*/
	if (0 == leaf_ptr->skip_len)
		{
		FRET (leaf_ptr->routes.route_ptr);
		}
	else
		{
		/* Return the prefix last element in the list of skipped routes.*/
		FRET (leaf_ptr->routes.route_ptr_array[leaf_ptr->num_routes - 1]);
		}
	}

static int
oms_ptree_leaf_route_set (OmsT_Ptree_Node* leaf_ptr, OmsT_Ptree_Entry* leaf_route_ptr)
	{
	int 		skip_index;
	/** Store the given route in a leaf node.							**/

	FIN (oms_ptree_leaf_route_set (leaf_ptr, leaf_route_ptr));

	/* If there are no skipped bits just set the new route as the node	*/
	/* route.															*/
	if (0 == leaf_ptr->skip_len)
		{
		leaf_ptr->routes.route_ptr = leaf_route_ptr;
		skip_index = OMSC_PTREE_SKIP_INDEX_NODE_ROUTE;
		}
	else
		{
		/* We need to create a skip route array or size 1.				*/
		leaf_ptr->routes.route_ptr_array = oms_ptree_route_ptr_array_mem_alloc (1);
		leaf_ptr->routes.route_ptr_array[0] = leaf_route_ptr;
		skip_index = 0;
		}

	/* Either way the number of routes is now 1.						*/
	leaf_ptr->num_routes = 1;

	FRET (skip_index);
	}

static OpT_Boolean
oms_ptree_node_entry_exists (const OmsT_Ptree_Node* node_ptr, const OmsT_Ptree_Address address,
	int prefix_len, OpT_uInt16* skip_index_ptr)
	{
	OpT_Boolean		entry_exists;
	int				i;

	/** Checks whether a particular entry exists in the node.			**/

	FIN (oms_ptree_node_entry_exists (node_ptr, address, prefix_len, skip_index_ptr));

	/* If there are no routes in the node return false immediately.		*/
	if (0 == node_ptr->num_routes)
		{
		FRET (OPC_FALSE);
		}

	/* If there are no skipped bits, we only need to worry about the	*/
	/* node route.														*/
	if (0 == node_ptr->skip_len)
		{
		/* If the prefix lengths are not the same, return false.		*/
		if (node_ptr->routes.route_ptr->prefix_len != prefix_len)
			{
			entry_exists = OPC_FALSE;
			}
		else
			{
			/* Compare the addresses.									*/
			entry_exists = oms_ptree_bits_equal ((OpT_uInt32*) address,
				(OpT_uInt32*) oms_ptree_entry_addr_get (node_ptr->routes.route_ptr), prefix_len, PRGC_NIL);

			/* Set the skip index to the node entry irrespective of		*/
			/* whether or not we are returning true.					*/
			*skip_index_ptr = OMSC_PTREE_SKIP_INDEX_NODE_ROUTE;
			}
		}
	else
		{
		/* Initialize the entry_exists variable to false.				*/
		entry_exists = OPC_FALSE;

		/* Loop through the list of skipped routes looking for a match.	*/
		for (i = 0; i < node_ptr->num_routes; i++)
			{
			/* The prefix lengths have to match.						*/
			if (prefix_len == node_ptr->routes.route_ptr_array[i]->prefix_len)
				{
				/* Prefix_lengths are the same compare the addresses.	*/
				entry_exists = oms_ptree_bits_equal ((OpT_uInt32*) address,
					(OpT_uInt32*) oms_ptree_entry_addr_get (node_ptr->routes.route_ptr_array[i]), prefix_len, PRGC_NIL);

				/* Fill in the skip index anyway.						*/
				*skip_index_ptr = i;

				/* None of the other routes will have the same prefix	*/
				/* length. Stop searching.								*/
				break;
				}
			}
		}

	FRET (entry_exists);
	}

static OmsT_Ptree_Entry*
oms_ptree_leaf_node_remove (OmsT_Ptree* table_ptr, OmsT_Ptree_Entry_Index entry_index)
	{
	OmsT_Ptree_Node*		leaf_ptr;
	OmsT_Ptree_Node*		parent_node_ptr;
	OmsT_Ptree_Node*		other_child_ptr;
	OmsT_Ptree_Node*		temp_children_ptr;
	OmsT_Ptree_Entry*		removed_route_ptr;

	/** Remove the leaf node at the top of the stack from the tree. The	**/
	/** tree will need to be restructured appropriately.				**/

	FIN (oms_ptree_leaf_node_remove (table_ptr, entry_index));

	/* Special case: If the entry being removed is the only entry in the*/
	/* tree, leaf_ptr will be the root and hence parent_node_ptr will	*/
	/* be NIL.															*/
	if (1 == table_ptr->num_entries)
		{
		assert (table_ptr->root.num_routes == 1);
		if (table_ptr->root.skip_len > 0)
			{
			removed_route_ptr = table_ptr->root.routes.route_ptr_array[0];
			prg_mem_free (table_ptr->root.routes.route_ptr_array);
			}
		else
			{
			removed_route_ptr = table_ptr->root.routes.route_ptr;
			}
		table_ptr->root.skip_len = 0;
		table_ptr->root.num_routes = 0;
		table_ptr->root.routes.route_ptr = PRGC_NIL;

		FRET (removed_route_ptr);
		}

	/* Get a pointer to the leaf node to be removed.					*/
	leaf_ptr = oms_ptree_node_stack_pop (entry_index);

	/* Also a pointer to the parent of the current node.				*/
	parent_node_ptr = oms_ptree_node_stack_pop (entry_index);

	/* Also get a pointer to the other child of the parent. To do this	*/
	/* we need to first determine whether the leaf we are looking at is	*/
	/* the right child or the left child.								*/
	if (leaf_ptr == parent_node_ptr->children_ptr)
		{
		/* This leaf is the left child.									*/
		other_child_ptr = parent_node_ptr->children_ptr + 1;
		}
	else
		{
		/* This leaf must be the right child.							*/
		assert (leaf_ptr == parent_node_ptr->children_ptr + 1);
		other_child_ptr = parent_node_ptr->children_ptr;
		}

	/* Merge the skip routes of the parent and the other child.			*/
	/* This function will also update the skip length of the parent.	*/
	oms_ptree_skip_routes_merge (parent_node_ptr, other_child_ptr);

	/* Get a pointer to the route that is being removed.				*/
	if (leaf_ptr->skip_len)
		{
		removed_route_ptr = leaf_ptr->routes.route_ptr_array[0];
		prg_mem_free (leaf_ptr->routes.route_ptr_array);
		}
	else
		{
		removed_route_ptr = leaf_ptr->routes.route_ptr;
		}

	/* The children array of the parent will now be set to that of the	*/
	/* other child. Store this value in a temporary variable before		*/
	/* freeing the memory allocated to the child nodes.					*/
	temp_children_ptr = other_child_ptr->children_ptr;
	prg_mem_free (parent_node_ptr->children_ptr);
	parent_node_ptr->children_ptr = temp_children_ptr;

	/* Return the route being removed.									*/
	FRET (removed_route_ptr);
	}

static void
oms_ptree_skip_routes_merge (OmsT_Ptree_Node* parent_ptr, const OmsT_Ptree_Node* child_ptr)
	{
	OmsT_Ptree_Entry**		new_route_ptr_array;

	/** Combine the skipped routes of a parent and a child.				**/

	FIN (oms_ptree_skip_routes_merge (parent_ptr, child_ptr));

	/* Handle the special case where the child does not have any		*/
	/* skipped routes.													*/
	if (0 == child_ptr->num_routes)
		{
		/* There are no routes in the child node.						*/

		/* If the skip length of the parent is currently 0 and it has a */
		/* node route, then we need to to create a route array at the	*/
		/* parent because its skip length is going to become non-zero.	*/
		if ((0 == parent_ptr->skip_len) && (parent_ptr->num_routes != 0))
			{
			/* Allocate enough memory for a route array of size 1.		*/
			new_route_ptr_array = oms_ptree_route_ptr_array_mem_alloc (1);
			
			/* Store the node route as the only element in the array.	*/
			new_route_ptr_array[0] = parent_ptr->routes.route_ptr;
			
			/* Store the route array in the parent node.				*/
			parent_ptr->routes.route_ptr_array = new_route_ptr_array;
			}
		
		/* Just update the skip length of the parent and exit.			*/
		parent_ptr->skip_len += (child_ptr->skip_len + 1);

		FOUT;
		}
	/* If the parent does not have any skipped routes, we can re-use	*/
	/* the route array of the child.									*/
	else if (0 == parent_ptr->num_routes)
		{
		/* Update the skip length of the parent.						*/
		parent_ptr->skip_len += (child_ptr->skip_len + 1);

		/* Set the number of routes in the parent.						*/
		parent_ptr->num_routes = child_ptr->num_routes;

		/* If the routes are stored in an array in the child, we can	*/
		/* re-use the array.											*/
		if (child_ptr->skip_len)
			{
			/* Use the route array of the child in the parent.			*/
			parent_ptr->routes.route_ptr_array = child_ptr->routes.route_ptr_array;
			}
		else
			{
			/* There is only one route in the child and it is the node	*/
			/* route. Create an array to hold it in the parent.			*/
			parent_ptr->routes.route_ptr_array = oms_ptree_route_ptr_array_mem_alloc (1);
			parent_ptr->routes.route_ptr_array [0] = child_ptr->routes.route_ptr;
			}

		FOUT;
		}

	/* Both the parent and the child have routes. We need to create a	*/
	/* new array to hold all of them.									*/

	/* Allocate enough memory to hold the routes.						*/
	new_route_ptr_array = oms_ptree_route_ptr_array_mem_alloc (parent_ptr->num_routes + child_ptr->num_routes);

	/* Copy the parent's skipped routes into the new array.				*/
	if (0 == parent_ptr->skip_len)
		{
		new_route_ptr_array[0] = parent_ptr->routes.route_ptr;
		}
	else
		{
		prg_mem_copy (parent_ptr->routes.route_ptr_array, new_route_ptr_array,
			parent_ptr->num_routes * sizeof (OmsT_Ptree_Entry*));
		/* Free the memory allocated to the existing array.				*/
		prg_mem_free (parent_ptr->routes.route_ptr_array);
		}

	/* Copy the child's skipped routes also.							*/
	if (0 == child_ptr->skip_len)
		{
		new_route_ptr_array[parent_ptr->num_routes] = child_ptr->routes.route_ptr;
		}
	else
		{
		prg_mem_copy (child_ptr->routes.route_ptr_array,
			new_route_ptr_array + parent_ptr->num_routes,
			child_ptr->num_routes * sizeof (OmsT_Ptree_Entry*));
		/* Free the memory allocated to the existing array.				*/
		prg_mem_free (child_ptr->routes.route_ptr_array);
		}

	/* Store the new array in the parent node.							*/
	parent_ptr->routes.route_ptr_array = new_route_ptr_array;

	/* Update the number of routes in the parent.						*/
	parent_ptr->num_routes += child_ptr->num_routes;

	/* Update the skip length of the parent.							*/
	parent_ptr->skip_len += (child_ptr->skip_len + 1);

	FOUT;
	}

static OmsT_Ptree_Entry*
oms_ptree_intermediate_route_remove (OmsT_Ptree_Node* node_ptr, int skip_index)
	{
	OmsT_Ptree_Entry*		removed_route_ptr;
	OmsT_Ptree_Entry*		temp_route_ptr;

	/** Removes the route at the specified position from the node.		**/

	FIN (oms_ptree_intermediate_route_remove (node_ptr, skip_index));

	/* Special case, the route to be removed is the node route.			*/
	if (OMSC_PTREE_SKIP_INDEX_NODE_ROUTE == skip_index)
		{
		/* There should not be any skipped bits in this node and this	*/
		/* should not be a leaf route.									*/
		assert (node_ptr->skip_len == 0);
		assert (PRGC_NIL != node_ptr->children_ptr);
		assert (node_ptr->num_routes == 1);

		/* The route being removed needs to be returned.				*/
		removed_route_ptr = node_ptr->routes.route_ptr;
		node_ptr->routes.route_ptr = PRGC_NIL;
		node_ptr->num_routes = 0;
		}
	else
		{
		/* Make sure that the skip index is valid.						*/
		assert (skip_index < node_ptr->num_routes);

		/* If this is leaf route, the number of routes has to be		*/
		/* at least 2.													*/
		assert ((PRGC_NIL != node_ptr->children_ptr) || (node_ptr->num_routes > 1));

		/* Store the entry being removed.								*/
		removed_route_ptr = node_ptr->routes.route_ptr_array[skip_index];
		
		/* Decrement the number of routes.								*/
		--(node_ptr->num_routes);

		/* If this is a leaf node and the route being removed is the	*/
		/* last route in the skip array, we need to update the skip		*/
		/* length.														*/
		if ((PRGC_NIL == node_ptr->children_ptr) && (skip_index == node_ptr->num_routes))
			{
			node_ptr->skip_len -= (removed_route_ptr->prefix_len -
				node_ptr->routes.route_ptr_array[skip_index - 1]->prefix_len);
			}

		/* If there are no more routes, free the memory allocated to the*/
		/* array.														*/
		if (0 == node_ptr->num_routes)
			{
			prg_mem_free (node_ptr->routes.route_ptr_array);
			node_ptr->routes.route_ptr_array = PRGC_NIL;
			}
		else if (0 == node_ptr->skip_len)
			{
			/* The skip length of the node has become 0. The number of	*/
			/* routes has to be 1.										*/
			assert (1 == node_ptr->num_routes);

			/* Make the only route the node route.						*/
			/* Store it in a local variable.							*/
			temp_route_ptr = node_ptr->routes.route_ptr_array[0];
			prg_mem_free (node_ptr->routes.route_ptr_array);
			node_ptr->routes.route_ptr = temp_route_ptr;
			}
		else if (skip_index < node_ptr->num_routes)
			{
			/* There is at least one route after the one we removed in	*/
			/* the array. Move them up.									*/
			memmove (node_ptr->routes.route_ptr_array + skip_index,
				node_ptr->routes.route_ptr_array + skip_index + 1,
				(node_ptr->num_routes - skip_index) * sizeof (OmsT_Ptree_Entry*));
			}
		}

	/* Return the removed route entry.									*/
	FRET (removed_route_ptr);
	}

static void
oms_ptree_entry_index_increment (OmsT_Ptree_Entry_Index entry_index)
	{
	OmsT_Ptree_Node*		curr_node_ptr;
	OmsT_Ptree_Node*		prev_node_ptr;

	/** Makes the given entry index structure point to the next entry.	**/

	FIN (oms_ptree_entry_index_increment (entry_index));

	/* The algorithm goes something like this.							*/
	/* 1) If the current skip index is invalid, pick the first skipped	*/
	/* route or the node route, if either of them is available.			*/
	/* 2) If there are any more skipped routes in the current node, make*/
	/* the entry index point to the next skip route.					*/
	/* 3) Unless the current node is a leaf, move to the left child and	*/
	/* repeat the algorithm.											*/
	/* 4) If we are the last route of a leaf node, start going back 	*/
	/* until we reach a node from which we had chosen the left child.	*/
	/* Pick the right child and repeat the algorithm.					*/
	while (entry_index->stack_size)
		{
		/* Access the node at the top of the stack.						*/
		curr_node_ptr = oms_ptree_node_stack_access (entry_index);

		/* Check for case 1.											*/
		if (OMSC_PTREE_SKIP_INDEX_INVALID == entry_index->skip_index)
			{
			/* Check if the current node has at least one route.		*/
			if (curr_node_ptr->num_routes > 0)
				{
				/* Check if it is a node route or a skipped route.		*/
				if (0 == curr_node_ptr->skip_len)
					{
					/* Node route.										*/
					entry_index->skip_index = OMSC_PTREE_SKIP_INDEX_NODE_ROUTE;
					}
				else
					{
					/* Pick the first skipped route.					*/
					entry_index->skip_index = 0;
					}

				/* We have found the next route. break.					*/
				FOUT;
				}
			}
		/* Check for case 2.											*/
		else if ((entry_index->skip_index != OMSC_PTREE_SKIP_INDEX_NODE_ROUTE) &&
				 (entry_index->skip_index < (curr_node_ptr->num_routes - 1)))
			{
			/* Just increment the skip index.							*/
			++(entry_index->skip_index);

			/* Break out of the loop.									*/
			FOUT;
			}

		/* Case 3.														*/
		if (PRGC_NIL != curr_node_ptr->children_ptr)
			{
			/* Push the left child into the stack.						*/
			oms_ptree_node_stack_push (entry_index, curr_node_ptr->children_ptr);

			/* Set the skip index to an invalid value.					*/
			entry_index->skip_index = OMSC_PTREE_SKIP_INDEX_INVALID;

			/* Repeat the algorithm.									*/
			continue;
			}

		/* Case 4.														*/
		/* Remove the current node from the stack.						*/
		prev_node_ptr = oms_ptree_node_stack_pop (entry_index);
		while (entry_index->stack_size)
			{
			prev_node_ptr = curr_node_ptr;
			curr_node_ptr = oms_ptree_node_stack_access (entry_index);

			/* Is prev_node_ptr the right child or the left child?		*/
			if (prev_node_ptr == curr_node_ptr->children_ptr)
				{
				/* It is the left child. Push the right child into the	*/
				/* stack and resume the algorithm.						*/
				oms_ptree_node_stack_push (entry_index, curr_node_ptr->children_ptr + 1);
				entry_index->skip_index = OMSC_PTREE_SKIP_INDEX_INVALID;
				/* Break out of the inner loop.							*/
				break;
				}
			else
				{
				/* It must be the right child.							*/
				assert (prev_node_ptr == curr_node_ptr->children_ptr + 1);

				/* We need to keep going up.							*/
				curr_node_ptr = oms_ptree_node_stack_pop (entry_index);
				}
			}
		}

	/* If we are here it means that the stack has become empty. Push	*/
	/* the root node back into the stack.								*/
	oms_ptree_node_stack_push (entry_index, curr_node_ptr);
	entry_index->skip_index = OMSC_PTREE_SKIP_INDEX_INVALID;

	FOUT;
	}

static void
oms_ptree_entry_index_decrement (OmsT_Ptree_Entry_Index entry_index)
	{
	OmsT_Ptree_Node*		curr_node_ptr;
	OmsT_Ptree_Node*		prev_node_ptr;

	/** Makes the given entry index structure point to the prev entry.	**/

	FIN (oms_ptree_entry_index_decrement (entry_index));

	/* The algorithm goes something like this.							*/
	/* 1) If the current skip index is invalid, move down the tree		*/
	/* choosing the right child until we hit a leaf node. Pick the		*/
	/* leaf route.														*/
	/* 2) If there are any routes shorter than the current route in the	*/
	/* the node, choose the next shorter one.							*/
	/* If neither of the above two cases are true, start moving up the	*/
	/* tree. There are two possible scenarios.							*/
	/* 3) If we chose the left child from the current node, and it has	*/
	/* at least one route, pick the longest route at the node.			*/
	/* 4) If we chose the right child from the current node, choose the	*/
	/* left child from that node. Set the skip index to invalid and		*/
	/* repeat the algorithm.											*/
	while (entry_index->stack_size)
		{
		/* Access the node at the top of the stack.						*/
		curr_node_ptr = oms_ptree_node_stack_access (entry_index);

		/* Check for case 1.											*/
		if (OMSC_PTREE_SKIP_INDEX_INVALID == entry_index->skip_index)
			{
			while (PRGC_NIL != curr_node_ptr->children_ptr)
				{
				/* Push the right child into the stack.					*/
				curr_node_ptr = curr_node_ptr->children_ptr + 1;
				oms_ptree_node_stack_push (entry_index, curr_node_ptr);
				}

			/* We have hit a leaf node. Choose the leaf route.			*/
			if (curr_node_ptr->skip_len)
				{
				entry_index->skip_index = curr_node_ptr->num_routes - 1;
				}
			else
				{
				entry_index->skip_index = OMSC_PTREE_SKIP_INDEX_NODE_ROUTE;
				}
			FOUT;
			}

		/* Check for case 2.											*/
		if ((entry_index->skip_index != OMSC_PTREE_SKIP_INDEX_NODE_ROUTE) &&
			(entry_index->skip_index > 0))
			{
			/* Just decrement the skip index.							*/
			--(entry_index->skip_index);

			/* Break out of the loop.									*/
			FOUT;
			}

		/* Case 3/4.													*/
		/* Remove the current node from the stack.						*/
		prev_node_ptr = oms_ptree_node_stack_pop (entry_index);
		while (entry_index->stack_size)
			{
			prev_node_ptr = curr_node_ptr;
			curr_node_ptr = oms_ptree_node_stack_access (entry_index);

			/* Is prev_node_ptr the right child or the left child?		*/
			if (prev_node_ptr == curr_node_ptr->children_ptr + 1)
				{
				/* Case 4.												*/
				/* It is the right child. Push the left child into the	*/
				/* stack and resume the algorithm.						*/
				oms_ptree_node_stack_push (entry_index, curr_node_ptr->children_ptr);
				entry_index->skip_index = OMSC_PTREE_SKIP_INDEX_INVALID;
				/* Break out of the inner loop.							*/
				break;
				}
			else
				{
				/* It must be the left child.							*/
				assert (prev_node_ptr == curr_node_ptr->children_ptr);

				/* Check if the current node has any routes.			*/
				if (curr_node_ptr->num_routes)
					{
					/* Case 3.											*/
					/* Pick the longest routes.							*/
					if (0 == curr_node_ptr->skip_len)
						{
						/* pick the node route.							*/
						entry_index->skip_index = OMSC_PTREE_SKIP_INDEX_NODE_ROUTE;
						}
					else
						{
						entry_index->skip_index = curr_node_ptr->num_routes - 1;
						}
					FOUT;
					}
				curr_node_ptr = oms_ptree_node_stack_pop (entry_index);
				}
			}
		}

	/* If we are here it means that the stack has become empty. Push	*/
	/* the root node back into the stack.								*/
	oms_ptree_node_stack_push (entry_index, curr_node_ptr);
	entry_index->skip_index = OMSC_PTREE_SKIP_INDEX_INVALID;

	FOUT;
	}

static char*
oms_ptree_node_print (OmsT_Ptree_Node* node_ptr, char* node_str)
	{
	/** Print the contents of the given node.							**/

	FIN (oms_ptree_node_print (node_ptr, node_str));

	sprintf (node_str, "%hd:%hd", node_ptr->skip_len, node_ptr->num_routes);

	FRET (node_str);
	}

static void
oms_ptree_root_route_set (OmsT_Ptree* table_ptr, OmsT_Ptree_Entry* entry_ptr)
	{
	/** The table is currently empty. Store the given route in the root	**/
	/** node.															**/

	FIN (oms_ptree_root_route_set (table_ptr, entry_ptr));

	table_ptr->root.skip_len = entry_ptr->prefix_len;
	table_ptr->root.num_routes = 1;

	/* If there are any skip bits we need to create a skip routes array.*/
	/* Otherwise, just store the route as the node route.				*/
	if (entry_ptr->prefix_len > 0)
		{
		table_ptr->root.routes.route_ptr_array = oms_ptree_route_ptr_array_mem_alloc (1);
		table_ptr->root.routes.route_ptr_array[0] = entry_ptr;
		}
	else
		{
		table_ptr->root.routes.route_ptr = entry_ptr;
		}

	FOUT;
	}

static OmsT_Ptree_Entry_Index
oms_ptree_entry_index_get (OmsT_Ptree* table_ptr)
	{
	OmsT_Ptree_Entry_Index	entry_index;

	/** Return an empty entry index structure. If the retain entry index**/
	/** flag is set in the tree, return the current entry index			**/
	/** of the tree instead of creating a new one. Otherwise create a	**/
	/** a new structure.												**/

	FIN (oms_ptree_entry_index_get (table_ptr));

	/* Check if the retain entry index flag is set.						*/
	if (table_ptr->retain_entry_index)
		{
		/* Use the current entry index of the table.					*/
		entry_index = table_ptr->curr_entry_index;

		/* Reset the contents.											*/
		oms_ptree_entry_index_init (entry_index);
		}
	else
		{
		/* Retain entry index is not set. Create a new entry index.		*/
		entry_index = oms_ptree_entry_index_create (table_ptr);
		}

	FRET (entry_index);
	}

/* External function definitions.										*/

DLLEXPORT OmsT_Ptree*
oms_ptree_create (int addr_len)
	{
	OmsT_Ptree*				ptree_ptr;

	/** Create an empty ptree.											**/
	FIN (oms_ptree_create (addr_len));

	/* Intialize the ptree package.										*/
	oms_ptree_package_init ();

	/* The length has to be a multiple of 32.							*/
	if (0 != addr_len % 32)
		{
		FRET (PRGC_NIL);
		}

	/* Allocate enough memory to hold the tree structure				*/
	ptree_ptr = (OmsT_Ptree*) prg_pmo_alloc (oms_ptree_pmh);

	/* Initialize the root node.										*/
	ptree_ptr->root.skip_len		= 0;
	ptree_ptr->root.num_routes		= 0;
	ptree_ptr->root.routes.route_ptr= PRGC_NIL;
	ptree_ptr->root.children_ptr	= PRGC_NIL;

	/* Initialize the number of entries in the tree.					*/
	ptree_ptr->num_entries			= 0;

	/* Store the address length.										*/
	ptree_ptr->addr_length = addr_len;

	/* Assume always persistent for now.								*/	
	ptree_ptr->retain_entry_index = OPC_TRUE;

	/* Initialize the current entry_information.						*/
	if (ptree_ptr->retain_entry_index)
		{
		ptree_ptr->curr_entry_index = oms_ptree_entry_index_create (ptree_ptr);
		ptree_ptr->curr_position = -1;
		}
	else
		{
		ptree_ptr->curr_entry_index		= OMSC_PTREE_ENTRY_INDEX_INVALID;
		ptree_ptr->curr_position		= -1;
		}

	/* Set the entry create proc appropriately depending on the length	*/
	switch (addr_len)
		{
		case 32:
			ptree_ptr->entry_create_proc = oms_ptree_32bit_entry_create;
			break;
		case 128:
			ptree_ptr->entry_create_proc = oms_ptree_128bit_entry_create;
			break;
		default:
			ptree_ptr->entry_create_proc = oms_ptree_generic_entry_create;
			break;
		}

	FRET (ptree_ptr);
	}

DLLEXPORT OmsT_Ptree_Entry*
oms_ptree_entry_add (OmsT_Ptree* table_ptr, OmsT_Ptree_Address address, int prefix_len,
	void* src_obj_ptr, int options, OmsT_Ptree_Entry** old_entry_pptr)
	{
	OmsT_Ptree_Node*				curr_node_ptr;
	int								bitpos = -1;
	int								match_len;
	int								min_prefix_len;
	OpT_Boolean						keep_route;
	OmsT_Ptree_Entry_Index			entry_index;
	OmsT_Ptree_Entry*				new_entry_ptr;

	/** Add an entry to the table.										**/
	FIN (oms_ptree_entry_add (table_ptr, address, prefix_len, ...));

	/* Initialize the old_entry_ptr to NIL.								*/
	*old_entry_pptr = PRGC_NIL;

	/* Special case. There are no entries in the table currently.		*/
	if (0 == table_ptr->num_entries)
		{
		/* Store the entry in the root node.							*/
		new_entry_ptr = oms_ptree_entry_create (table_ptr, address, prefix_len, src_obj_ptr);
		oms_ptree_root_route_set (table_ptr, new_entry_ptr);

		/* The number of entries is now 1.								*/
		table_ptr->num_entries = 1;

		/* If debugging is enabled, verify the integrity of the tree.	*/
		oms_ptree_verify (table_ptr);

		FRET (new_entry_ptr);
		}

	/* Process the options.												*/
	keep_route = (OpT_Boolean) ((options & OMSC_PTREE_ADD_KEEP_ROUTE) != 0);

	/* Create an entry index structure unless the current_entry_index	*/
	/* is persistent.													*/
	entry_index = oms_ptree_entry_index_get (table_ptr);

	/* Start with the root node.										*/
	curr_node_ptr = &(table_ptr->root);

	/* Keep moving down the tree until we hit a leaf node.				*/
	while (PRGC_NIL != curr_node_ptr->children_ptr)
		{
		/* If this node has at least one route that is longer than the	*/
		/* entry being inserted, we can stop. The minimum length of		*/
		/* a route at this node is bitpos + 1.							*/
		if ((prefix_len <= (bitpos + 1)) && (curr_node_ptr->num_routes > 0))
			{
			break;
			}

		/* Increment bitpos so that it stores the index of the last bit	*/
		/* of this node. i.e the bit that decides whether we go right or*/
		/* left from here. Normally we just have to increment the bitpos*/
		/* by 1, but if there are bits being skipped, it needs to be	*/
		/* incremented by that value also.								*/
		bitpos += (curr_node_ptr->skip_len + 1);

		/* Get the bit at the bitpos position. The value of this		*/
		/* Push the current node into the stack.						*/
		oms_ptree_node_stack_push (entry_index, curr_node_ptr);

		/* bit will decide whether we go left or right from here.		*/
		curr_node_ptr = curr_node_ptr->children_ptr + oms_ptree_addr_bit_get ((OpT_uInt32*) address, bitpos);
		}

	/* Push the current node into the stack.							*/
	oms_ptree_node_stack_push (entry_index, curr_node_ptr);

	/* If we hit a leaf entry, get the lower of the prefix lengths of	*/
	/* the leaf entry and that of the entry being inserted.				*/
	if (PRGC_NIL == curr_node_ptr->children_ptr)
		{
		min_prefix_len = MIN (prefix_len, oms_ptree_leaf_longest_prefix_len_get (curr_node_ptr));
		}
	else
		{
		/* We stopped at an intermediate node because the prefix length	*/
		/* was short. Use it as the minimum prefix length.				*/
		min_prefix_len =  prefix_len;
		}

	/* Check if the first min_prefix_len bits are the same.				*/
	if (oms_ptree_bits_equal ((OpT_uInt32*) address, (OpT_uInt32*)
		oms_ptree_entry_addr_get (oms_ptree_leaf_route_get (curr_node_ptr)), min_prefix_len, &match_len))
		{
		/* The bits are the same. The new route is a less specific route*/
		/* of an existing entry. Remove all the entries following it	*/
		/* from the node stack.											*/
		oms_ptree_node_stack_prune (entry_index, min_prefix_len);

		/* The new route needs to be added to the node at the top of	*/
		/* the stack.													*/
		curr_node_ptr = oms_ptree_node_stack_access (entry_index);
		entry_index->skip_index = oms_ptree_node_route_add (table_ptr, curr_node_ptr,
			address, prefix_len, src_obj_ptr, keep_route, old_entry_pptr);
		}
	else
		{
		/* At least one of bits that we skipped did not match. The		*/
		/* number of initial bits that did match is stored in the		*/
		/* match_len variable. Remove all the nodes longer than this 	*/
		/* value from the node stack.									*/
		bitpos = oms_ptree_node_stack_prune (entry_index, match_len);

		/* Get the entry at the top of the stack.						*/
		curr_node_ptr = oms_ptree_node_stack_access (entry_index);

		/* Create a new branch from this node.							*/
		oms_ptree_branch (table_ptr, curr_node_ptr, bitpos, match_len,
			address, prefix_len, src_obj_ptr, keep_route, old_entry_pptr, entry_index);
		}

	/* Get a pointer to the new route.									*/
	new_entry_ptr = oms_ptree_entry_access_by_index (table_ptr, entry_index);

	/* If the retain entry index flag is set, we would have used the	*/
	/* curr_entry_index in this function. We must reset the entry index	*/
	/* and the current position because the entry index no longer		*/
	/* points to the entry at current position. If the retain entry		*/
	/* index flag is not set, destroy the entry index we created.		*/
	if (table_ptr->retain_entry_index)
		{
		oms_ptree_entry_index_init (entry_index);
		table_ptr->curr_position = -1;
		}
	else
		{
		oms_ptree_entry_index_destroy (entry_index);
		}

	/* Unless there was an existing entry, increment the number of		*/
	/* entries.															*/
	if (PRGC_NIL == *old_entry_pptr)
		{
		++(table_ptr->num_entries);

		/* Since the tree structure has changed, invalidate the current	*/
		/* entry index. If the retain entry index flag is set, we would	*/
		/* have done this already.										*/
		if ((!table_ptr->retain_entry_index) &&
			(OMSC_PTREE_ENTRY_INDEX_INVALID != table_ptr->curr_entry_index))
			{
			oms_ptree_entry_index_destroy (table_ptr->curr_entry_index);
			table_ptr->curr_entry_index = OMSC_PTREE_ENTRY_INDEX_INVALID;
			table_ptr->curr_position = -1;
			}
		}

	/* If debugging is enabled, verify the integrity of the tree.		*/
	oms_ptree_verify (table_ptr);

	/* Return success.													*/
	FRET (new_entry_ptr);
	}

DLLEXPORT OmsT_Ptree_Node_Stack* 
oms_ptree_entry_index_create (OmsT_Ptree* table_ptr)
	{
	OmsT_Ptree_Node_Stack*		node_stack_ptr;

	/** Allocate enough memory for an entry index structure.			**/

	FIN (oms_ptree_entry_index_create (table_ptr));

	/* Allocate enough memory for the structure.						*/
	node_stack_ptr = (OmsT_Ptree_Node_Stack*) prg_pmo_alloc (oms_ptree_stack_pmh);

	/* Allocate enough memory for the array of nodes.					*/
	node_stack_ptr->node_stack = (OmsT_Ptree_Node**) prg_cmo_alloc
		(oms_ptree_node_array_cmh, table_ptr->addr_length * sizeof (OmsT_Ptree_Node*));

	/* Initilaize the variables to invalid values.						*/
	oms_ptree_entry_index_init (node_stack_ptr);

	FRET (node_stack_ptr);
	}

static void 
oms_ptree_entry_index_init (OmsT_Ptree_Node_Stack* node_stack_ptr)
	{
	/** Initialize the node stack strucuture.							*/

	FIN (oms_ptree_entry_index_init (node_stack_ptr));

	/* Initilaize the variables to invalid values.						*/
	node_stack_ptr->stack_size = 0;
	node_stack_ptr->skip_index = OMSC_PTREE_SKIP_INDEX_INVALID;

	FOUT;
	}

static void
oms_ptree_node_destroy (OmsT_Ptree_Node* node_ptr, OmsT_Ptree_Entry_Src_Obj_Free_Proc destroy_proc,
	void* state_ptr)
	{
	int				i;

	/** Free the memory allocated to the tree structure starting at		**/
	/** the given node.													**/

	FIN (oms_ptree_node_destroy (node_ptr, destroy_proc));

	/* Free the memory allocated to the entries in this node.			*/
	/* If the skip_len is non-zero, the entries will be stored in		*/
	/* an array.														*/
	if (node_ptr->skip_len)
		{
		/* Free the memory allocated to each element of the array.		*/
		for (i = 0; i < node_ptr->num_routes; i++)
			{
			/* Free the memory allocated to the ith entry.				*/
			oms_ptree_entry_destroy (node_ptr->routes.route_ptr_array[i], destroy_proc, state_ptr);
			}

		/* Free the memory allocated to the array itself.				*/
		if (PRGC_NIL != node_ptr->routes.route_ptr_array)
			{
			prg_mem_free (node_ptr->routes.route_ptr_array);
			}
		}
	else
		{
		/* Skip length is 0. The node entry if present will be stored in*/
		/* route_ptr.													*/
		if (0 != node_ptr->num_routes)
			{
			/* Free the memory allocated to the node route entry		*/
			oms_ptree_entry_destroy (node_ptr->routes.route_ptr, destroy_proc, state_ptr);
			}
		}

	/* Check if the given node is an internal node. If so, we need to	*/
	/* call this function recursively for the child nodes.				*/
	if (node_ptr->children_ptr)
		{
		/* Call this function for the first child.						*/
		oms_ptree_node_destroy (node_ptr->children_ptr, destroy_proc, state_ptr);

		/* Call this function for the second child.						*/
		oms_ptree_node_destroy (node_ptr->children_ptr + 1, destroy_proc, state_ptr);

		/* Free the memory allocated to the array of children.			*/
		prg_mem_free (node_ptr->children_ptr);
		}

	/* Note that we do not have to free the memory allocated to the		*/
	/* OmsT_Ptree_Node structure itself. That will be done when this	*/
	/* is called for the parent node.									*/
	FOUT;
	}

static void
oms_ptree_address_print (char* addr_str, OmsT_Ptree_Address address, int addr_length, int mask_len)
	{
	int					i;
	OpT_uInt32*			addr_array;

	/** Print the specified Ptree address and mask.						**/

	FIN (oms_ptree_address_print (addr_str, address, addr_length, mask_len));

	/* Cast the address as an array of 32 bit values.					*/
	addr_array = (OpT_uInt32*) address;

	/* Prepend a 0x to the addr string.									*/
	strcpy (addr_str, "0x");
	addr_str += 2;

	/* Print each 32 bit address component in hexadecimal format.		*/
	for (i = 0; i < (addr_length >> 5); i++)
		{
		/* Print the ith 32 bit address block.							*/
		addr_str += sprintf (addr_str, "%8x", addr_array [i]);
		}

	/* Add the prefix length.											*/
	sprintf (addr_str, "/%d", mask_len);

	FOUT;
	}

#ifdef OMSD_PTREE_DEBUG
static OpT_Boolean
oms_ptree_node_verify (OmsT_Ptree_Node* node_ptr, int length_so_far)
	{
	int						i, last_prefix_len = -1;
	OmsT_Ptree_Entry*		ith_entry_ptr;
	/** Verify the integrity of the tree structure below the given	**/
	/** node. Should be used for debugging purposes only.			**/

	FIN (oms_ptree_node_verify (node_ptr));

	/* The number of routes should be at most 1 more than the		*/
	/* skip length.													*/
	if (node_ptr->num_routes > (node_ptr->skip_len + 1))
		{
		FRET (OPC_FALSE);
		}

	/* If there are no routes, the entry_ptr/entry_ptr_array should	*/
	/* be NIL.														*/
	if ((0 == node_ptr->num_routes) && (PRGC_NIL != node_ptr->routes.route_ptr))
		{
		FRET (OPC_FALSE);
		}

	/* If there are any routes in this node, verify that their		*/
	/* prefix lengths are between length_so_far and					*/
	/* length_so_far + skip_length + 1 (both inclusive).			*/
	/* Also if there are multiple routes, they should be stored in	*/
	/* ascending order.												*/
	if (node_ptr->num_routes)
		{
		/* If the skip_len is non-zero, routes are stored in an		*/
		/* array.													*/
		if (node_ptr->skip_len)
			{
			/* Loop through the array of routes and ensure their	*/
			/* validity.											*/
			for (i = 0; i < node_ptr->num_routes; i++)
				{
				/* Get a handle to the ith entry in the array.		*/
				ith_entry_ptr = node_ptr->routes.route_ptr_array [i];

				/* Make sure that the prefix length is within bounds*/
				if ((ith_entry_ptr->prefix_len < length_so_far) ||
					(ith_entry_ptr->prefix_len > length_so_far + node_ptr->skip_len + 1))
					{
					FRET (OPC_FALSE);
					}

				/* Make sure the the prefix length is greater than	*/
				/* that of the previous entry.						*/
				if (ith_entry_ptr->prefix_len <= last_prefix_len)
					{
					FRET (OPC_FALSE);
					}

				/* Update the last_prefix_len.						*/
				last_prefix_len = ith_entry_ptr->prefix_len;
				}
			}
		else
			{
			/* The node only has a node entry.						*/

			/* Make sure that its prefix length is exactly			*/
			/* length_so_far.										*/
			if (node_ptr->routes.route_ptr->prefix_len != length_so_far)
				{
				FRET (OPC_FALSE);
				}
			}
		}

	/* If there are any children perform the check for those nodes also	*/
	if (node_ptr->children_ptr)
		{
		if (! oms_ptree_node_verify (node_ptr->children_ptr, length_so_far + 1 + node_ptr->skip_len))
			{
			FRET (OPC_FALSE);
			}

		if (! oms_ptree_node_verify (node_ptr->children_ptr + 1, length_so_far + 1 + node_ptr->skip_len))
			{
			FRET (OPC_FALSE);
			}
		}
	else
		{
		/* This is a leaf node. Verify that the prefix length of the	*/
		/* leaf node is length_so_far + node_ptr->skip_len				*/

		/* First make sure that it has at least one route.				*/
		if (0 == node_ptr->num_routes)
			{
			FRET (OPC_FALSE);
			}

		if (node_ptr->skip_len)
			{
			/* The leaf route is the last element in the array.			*/
			if (node_ptr->routes.route_ptr_array [node_ptr->num_routes - 1]->prefix_len != length_so_far + node_ptr->skip_len)
				{
				FRET (OPC_FALSE);
				}
			}
		/* If skip_len is 0, we would have performed the check earlier.	*/
		}

	/* All checks were OK.												*/
	FRET (OPC_TRUE);
	}

OpT_Boolean
oms_ptree_verify (OmsT_Ptree* ptree_ptr)
	{
	OpT_Boolean		status;

	/** Verify that there are no nodes with 0 skip length and 0 routes	**/
	/** but non-NIL	node routes.										**/

	FIN (oms_ptree_verify (ptree_ptr));

	/* Special case: The table is empty.								*/
	if (0 == ptree_ptr->num_entries)
		{
		/* Make sure that fields of the root node are correct.			*/
		status = (OpT_Boolean) 	((0 == ptree_ptr->root.num_routes) &&
								 (0 == ptree_ptr->root.skip_len) &&
								 (PRGC_NIL == ptree_ptr->root.routes.route_ptr) &&
								 (PRGC_NIL == ptree_ptr->root.children_ptr));
		}
	else
		{
		/* There is at least one entry in the tree.						*/
		status = oms_ptree_node_verify (&(ptree_ptr->root), 0);
		}

	if (OPC_FALSE == status)
		{
		op_sim_error (OPC_SIM_ERROR_ABORT, "Patricia Tree Verification failed", PRGC_NIL);
		}

	FRET (status);
	}

#endif /* #ifdef OMSD_PTREE_DEBUG	*/

DLLEXPORT void
oms_ptree_entry_index_destroy (OmsT_Ptree_Node_Stack* node_stack_ptr)
	{
	/** Frees the memory allocated to the entry index structure.		**/

	FIN (oms_ptree_entry_index_destroy (node_stack_ptr));

	/* Free the memory allocated to the node stack first.				*/
	prg_mem_free (node_stack_ptr->node_stack);

	/* Now free the memory allocated to the entry structure itself.		*/
	prg_mem_free (node_stack_ptr);

	FOUT;
	}

DLLEXPORT OmsT_Ptree_Entry*
oms_ptree_address_lookup (OmsT_Ptree* table_ptr, OmsT_Ptree_Address address)
	{
	OmsT_Ptree_Node*				curr_node_ptr;
	int								bitpos = -1;
	int								match_len;
	OmsT_Ptree_Entry_Index			entry_index;
	OmsT_Ptree_Entry*				best_route_ptr;

	/** Performs a longest prefix match for the given address.			**/

	FIN (oms_ptree_address_lookup (table_ptr, address));

	/* Special case: If the table is empty. return NIL.					*/
	if (0 == table_ptr->num_entries)
		{
		FRET (PRGC_NIL);
		}

	/* Create an entry index structure.									*/
	entry_index = oms_ptree_entry_index_get (table_ptr);

	/* Start with the root node.										*/
	curr_node_ptr = &(table_ptr->root);

	/* Keep moving down the tree until we hit a leaf node.				*/
	while (PRGC_NIL != curr_node_ptr->children_ptr)
		{
		/* Push the current node into the stack.						*/
		oms_ptree_node_stack_push (entry_index, curr_node_ptr);

		/* Increment the bit position by the number of bits that are	*/
		/* skipped on this node.										*/
		bitpos += (curr_node_ptr->skip_len + 1);

		/* Get the bit at the bitpos position. The value of this		*/
		/* bit will decide whether we go left or right from here.		*/
		curr_node_ptr = curr_node_ptr->children_ptr + oms_ptree_addr_bit_get ((OpT_uInt32*) address, bitpos);
		}

	/* Push the current node into the stack.							*/
	oms_ptree_node_stack_push (entry_index, curr_node_ptr);

	/* Check if the leaf route is the best route.						*/
	best_route_ptr = oms_ptree_leaf_route_get (curr_node_ptr);

	/* Check if the leaf route matches the given address. Since we might*/
	/* skipped a few bits on the way, it is possible that the match		*/
	/* might fail.														*/
	if (! oms_ptree_bits_equal ((OpT_uInt32*) address, (OpT_uInt32*)
		oms_ptree_entry_addr_get (best_route_ptr), best_route_ptr->prefix_len, &match_len))
		{
		/* At least one of bits that we skipped did not match. The		*/
		/* number of initial bits that did match is stored in the		*/
		/* match_len variable. Pick the longest route from the nodes	*/
		/* we passed through that meets the condition that its prefix	*/
		/* length is less than the match length.						*/
		best_route_ptr = oms_ptree_longest_route_get (entry_index, match_len);
		}

	/* If the retain entry index flag is set, we would have used the	*/
	/* curr_entry_index in this function. We must reset the entry index	*/
	/* and the current position because the entry index no longer		*/
	/* points to the entry at current position. If the retain entry		*/
	/* index flag is not set, destroy the entry index we created.		*/
	if (table_ptr->retain_entry_index)
		{
		oms_ptree_entry_index_init (entry_index);
		table_ptr->curr_position = -1;
		}
	else
		{
		oms_ptree_entry_index_destroy (entry_index);
		}


	/* Return the best route.											*/
	FRET (best_route_ptr);
	}

DLLEXPORT OmsT_Ptree_Entry_Index
oms_ptree_entry_exists (OmsT_Ptree* table_ptr, OmsT_Ptree_Address address, int prefix_len)
	{
	OmsT_Ptree_Node*				curr_node_ptr;
	int								bitpos = -1;
	OmsT_Ptree_Entry_Index			entry_index;

	/** Check if the given entry exists in the table. If it does, return**/
	/** its entry index.												**/
	FIN (oms_ptree_entry_exists (table_ptr, address, prefix_len));

	/* Create an entry index structure.									*/
	entry_index = oms_ptree_entry_index_create (table_ptr);

	/* Start with the root node.										*/
	curr_node_ptr = &(table_ptr->root);

	/* Keep moving down the tree until we hit a leaf node or we run out	*/
	/* bits in the address being compared.								*/
	while (PRGC_NIL != curr_node_ptr->children_ptr)
		{
		/* Increment bitpos so that it stores the index of the last bit	*/
		/* of this node. i.e the bit that decides whether we go right or*/
		/* left from here. Normally we just have to increment the bitpos*/
		/* by 1, but if there are bits being skipped, it needs to be	*/
		/* incremented by that value also.								*/
		bitpos += (curr_node_ptr->skip_len + 1);

		/* If the prefix length of the entry being inserted falls under	*/
		/* this node. there is no need to proceed any further.			*/
		if (prefix_len <= bitpos)
			{
			break;
			}

		/* Push the current node into the stack.						*/
		oms_ptree_node_stack_push (entry_index, curr_node_ptr);

		/* Get the bit at the bitpos position. The value of this		*/
		/* bit will decide whether we go left or right from here.		*/
		curr_node_ptr = &(curr_node_ptr->children_ptr [oms_ptree_addr_bit_get ((OpT_uInt32*) address, bitpos)]);
		}

	/* Push the current node into the stack.							*/
	oms_ptree_node_stack_push (entry_index, curr_node_ptr);

	/* If the entry exists, it will be in the current node				*/
	if (! oms_ptree_node_entry_exists (curr_node_ptr, address, prefix_len, &(entry_index->skip_index)))
		{
		/* The entry does not exist. Free the memory allocated to the	*/
		/* entry index.													*/
		oms_ptree_entry_index_destroy (entry_index);
		entry_index = OMSC_PTREE_ENTRY_INDEX_INVALID;
		}

	FRET (entry_index);
	}

DLLEXPORT OmsT_Ptree_Entry*
oms_ptree_entry_remove (OmsT_Ptree* table_ptr, OmsT_Ptree_Address address, int prefix_len)
	{
	OmsT_Ptree_Entry_Index		entry_index;
	OmsT_Ptree_Entry*			removed_entry_ptr;

	/** Removes an entry from the tree. If successful, the entry that	**/
	/** was removed is returned. If not, NIL is returned.				**/
	/** Note that the calling function is responsible for freeing the	**/
	/** the memory associated with the OmsT_Ptree_Entry structure.		**/

	FIN (oms_ptree_entry_remove (table_ptr, address, prefix_len));

	/* First call entry exists to check if the entry actually exists.	*/
	entry_index = oms_ptree_entry_exists (table_ptr, address, prefix_len);

	/* If there is no such entry in the tree, return NIL.				*/
	if (OMSC_PTREE_ENTRY_INDEX_INVALID == entry_index)
		{
		removed_entry_ptr = PRGC_NIL;
		}
	else
		{
		/* Call the function that will actually remove the entry.		*/
		removed_entry_ptr = oms_ptree_entry_remove_by_index (table_ptr, entry_index);

		/* Free the memory allocated to the entry_index.				*/
		oms_ptree_entry_index_destroy (entry_index);
		}

	/* Return the removed entry.										*/
	FRET (removed_entry_ptr);
	}

DLLEXPORT OmsT_Ptree_Entry*
oms_ptree_entry_remove_by_index (OmsT_Ptree* table_ptr, OmsT_Ptree_Entry_Index entry_index)
	{
	OmsT_Ptree_Node*			node_ptr;
	OmsT_Ptree_Entry*			removed_entry_ptr;

	/** Removes the entry pointed to by the specified entry index.		**/

	FIN (oms_ptree_entry_remove_by_index (table_ptr, entry_index));

	/* There are two possibilities.										*/
	/* 1) The route is a leaf route and the leaf node does not have any	*/
	/*	  skip routes. This case would require two nodes to be removed	*/
	/*	  the tree.														*/
	/* 2) The route being removed is the longest skip route of a leaf	*/
	/*	  node. In this case the skip length of the node will change,	*/
	/*	  the tree structure will not be affected.						*/
	/* 3) The route is a skip route or the node route of an internal	*/
	/*	  node. In this case neither the skip length nor the tree		*/
	/*	  structure will change.										*/

	/* Get the node at the top of the stack. The route will be stored	*/
	/* in this node.													*/
	node_ptr = oms_ptree_node_stack_access (entry_index);

	/* Check for Case 1.												*/
	if ((PRGC_NIL == node_ptr->children_ptr) && (1 == node_ptr->num_routes))
		{
		/* Case 1.														*/
		removed_entry_ptr = oms_ptree_leaf_node_remove (table_ptr, entry_index);
		}
	else
		{
		/* Case 2/3.													*/
		removed_entry_ptr = oms_ptree_intermediate_route_remove (node_ptr, entry_index->skip_index);
		}

	/* If the entry was successfully removed, decrement the number of	*/
	/* entries in the table.											*/
	if (PRGC_NIL != removed_entry_ptr)
		{
		--(table_ptr->num_entries);

		/* Since the tree structure has changed, invalidate the current	*/
		/* entry index.	If the retain entry index flag is set, do not	*/
		/* free the memory associated with it. Just reset it.			*/
		if (table_ptr->retain_entry_index)
			{
			oms_ptree_entry_index_init (table_ptr->curr_entry_index);
			}
		else if (OMSC_PTREE_ENTRY_INDEX_INVALID != table_ptr->curr_entry_index)
			{
			oms_ptree_entry_index_destroy (table_ptr->curr_entry_index);
			table_ptr->curr_entry_index = OMSC_PTREE_ENTRY_INDEX_INVALID;
			}
		table_ptr->curr_position = -1;
		}
	
	/* If debugging is enabled, verify the integrity of the tree.		*/
	oms_ptree_verify (table_ptr);

	FRET (removed_entry_ptr);
	}

DLLEXPORT int
oms_ptree_size (OmsT_Ptree* table_ptr)
	{
	/** Returns the number of entries in the tree.						**/

	FIN (oms_ptree_size (table_ptr));

	FRET (table_ptr->num_entries);
	}

DLLEXPORT OmsT_Ptree_Entry*
oms_ptree_entry_access (OmsT_Ptree* table_ptr, int ith_pos)
	{
	OmsT_Ptree_Entry*		ith_entry_ptr;
	int						offset;
	OpT_Boolean				destroy_entry_index = OPC_FALSE;

	/** Access the ith entry in the tree.								**/

	FIN (oms_ptree_entry_access (table_ptr, ith_pos));

	/* If the index specified is -1, free the memory allocated to the	*/
	/* entry_index and return.											*/
	if (-1 == ith_pos)
		{
		/* Free the memory allocated to the current entry index if		*/
		/* necessary.													*/
		if ((!table_ptr->retain_entry_index) &&
			(OMSC_PTREE_ENTRY_INDEX_INVALID != table_ptr->curr_entry_index))
			{
			oms_ptree_entry_index_destroy (table_ptr->curr_entry_index);
			table_ptr->curr_entry_index = OMSC_PTREE_ENTRY_INDEX_INVALID;
			table_ptr->curr_position = -1;
			}
		
		FRET (PRGC_NIL);
		}

	/* Make sure the index is valid.									*/
	if ((ith_pos < 0) || (ith_pos >= table_ptr->num_entries))
		{
		FRET (PRGC_NIL);
		}

	/* If the entry_index structure has not been initialized, do it now	*/
	if (OMSC_PTREE_ENTRY_INDEX_INVALID == table_ptr->curr_entry_index)
		{
		table_ptr->curr_entry_index = oms_ptree_entry_index_create (table_ptr);

		/* Push the root node into the stack.							*/
		oms_ptree_node_stack_push (table_ptr->curr_entry_index, &(table_ptr->root));

		table_ptr->curr_position = -1;
		}
	else if (0 == table_ptr->curr_entry_index->stack_size)
		{
		/* Push the root node into the stack.							*/
		oms_ptree_node_stack_push (table_ptr->curr_entry_index, &(table_ptr->root));

		table_ptr->curr_position = -1;
		}

	/* The entry index increment and decrement is cyclic. So for maximum*/
	/* efficiency, we want to find the minimum cyclic distance between	*/
	/* the current position and the requested position. The formula for	*/
	/* this is as follows.												*/
	/* a: the current position.											*/
	/* b: the requested position.										*/
	/* N: number of entries in the table.								*/
	/* c: required offset such that (a + c) % (N + 1) = b.				*/
	/* c = (((b-a) + (N+1)/2) % (N+1)) - (N+1)/2.						*/
	offset = oms_ptree_min_cyclic_distance_get (table_ptr->curr_position, ith_pos, table_ptr->num_entries);

	/* Handle the most common cases first.								*/
	switch (offset)
		{
		case 0:
			break;
		case 1:
			/* Increment the entry index once.							*/
			oms_ptree_entry_index_increment (table_ptr->curr_entry_index);
			++(table_ptr->curr_position);

			/* If the current position is now N - 1, the calling		*/
			/* function was most probably iterating through the tree and*/
			/* has now reached the end. Set the flag indicating that the*/
			/* entry index structure must be destroyed to save memory.	*/
			if (table_ptr->curr_position == table_ptr->num_entries - 1)
				{
				destroy_entry_index = OPC_TRUE;
				}
			break;
		case -1:
			/* Decrement the entry index once.							*/
			oms_ptree_entry_index_decrement (table_ptr->curr_entry_index);
			--(table_ptr->curr_position);
			/* If the current position is now 0, the calling			*/
			/* function was most probably iterating through the tree and*/
			/* has now reached the end. Set the flag indicating that the*/
			/* entry index structure must be destroyed to save memory.	*/
			if (table_ptr->curr_position == 0)
				{
				destroy_entry_index = OPC_TRUE;
				}
			break;
		default:
			if (offset > 0)
				{
				/* Increment the entry index the required number of times*/
				do
					{
					oms_ptree_entry_index_increment (table_ptr->curr_entry_index);
					table_ptr->curr_position = (table_ptr->curr_position + 1) % (table_ptr->num_entries + 1);
					}
				while (ith_pos != table_ptr->curr_position);
				}
			else
				{
				/* Decrement the entry index the required number of times*/
				do
					{
					oms_ptree_entry_index_decrement (table_ptr->curr_entry_index);
					table_ptr->curr_position = (table_ptr->curr_position + table_ptr->num_entries) % (table_ptr->num_entries + 1);
					}
				while (ith_pos != table_ptr->curr_position);
				}
			break;
		}

	/* Entry index will now point to the requested entry.				*/
	ith_entry_ptr = oms_ptree_entry_access_by_index
						(table_ptr, table_ptr->curr_entry_index); 

	/* Destroy the entry index if necessary.							*/
	if ((!table_ptr->retain_entry_index) && destroy_entry_index)
		{
		oms_ptree_entry_index_destroy (table_ptr->curr_entry_index);
		table_ptr->curr_entry_index = OMSC_PTREE_ENTRY_INDEX_INVALID;
		}

	/* If debugging is enabled, verify the integrity of the tree.		*/
	oms_ptree_verify (table_ptr);

	FRET (ith_entry_ptr);
	}

DLLEXPORT OmsT_Ptree_Entry*
oms_ptree_entry_access_by_index (OmsT_Ptree* PRG_ARG_UNUSED (table_ptr), OmsT_Ptree_Entry_Index entry_index)
	{
	OmsT_Ptree_Node*		curr_node_ptr;

	/** Returns the entry pointed to by the specified entry index.		**/

	FIN (oms_ptree_entry_access_by_index (table_ptr, entry_index));

	/* If the entry index is empty or invalid, return NIL.				*/
	if ((OMSC_PTREE_ENTRY_INDEX_INVALID == entry_index) ||
		(0 == entry_index->stack_size))
		{
		FRET (PRGC_NIL);
		}

	/* Get the entry at the top of the stack.							*/
	curr_node_ptr = oms_ptree_node_stack_access (entry_index);

	/* Check if it is a node route that is requested.					*/
	if (OMSC_PTREE_SKIP_INDEX_NODE_ROUTE == entry_index->skip_index)
		{
		/* Make sure that the current node does not have any skip bits	*/
		assert (0 == curr_node_ptr->skip_len);
		FRET (curr_node_ptr->routes.route_ptr);
		}
	else
		{
		/* Make sure that the skip index is valid.						*/
		assert (0 != curr_node_ptr->skip_len);
		assert (entry_index->skip_index < curr_node_ptr->num_routes);
		FRET (curr_node_ptr->routes.route_ptr_array[entry_index->skip_index]);
		}	
	}

DLLEXPORT void
oms_ptree_print (OmsT_Ptree* table_ptr)
	{
	OmsT_Ptree_Entry_Index	entry_index;
	char					node_str [16];
	OmsT_Ptree_Node*		curr_node_ptr;
	OmsT_Ptree_Node*		prev_node_ptr;

	/** Print the contents of the Patricia tree.						**/

	FIN (oms_ptree_print (table_ptr));

	/* Create an entry index structure.									*/
	entry_index = oms_ptree_entry_index_create (table_ptr);

	/* print out the number of entries.									*/
	printf ("Number of entries = %d\n\n", table_ptr->num_entries);

	/* Push the root node into the stack.								*/
	oms_ptree_node_stack_push (entry_index, &(table_ptr->root));
	while (entry_index->stack_size)
		{
		/* Print the node at the top of the stack.						*/
		curr_node_ptr = oms_ptree_node_stack_access (entry_index);
		oms_ptree_node_print (curr_node_ptr, node_str);
		printf ("%8s", node_str);

		/* Unless we are at a leaf node, move on to the left child.		*/
		if (PRGC_NIL != curr_node_ptr->children_ptr)
			{
			oms_ptree_node_stack_push (entry_index, curr_node_ptr->children_ptr);
			continue;
			}
		
		/* We have hit a leaf node.										*/
		/* Move back up the tree until we see encounter a node from		*/
		/* which we picked the left child. Pick the right child from	*/
		/* that node.													*/
		prev_node_ptr = oms_ptree_node_stack_pop (entry_index);
		while (entry_index->stack_size)
			{
			prev_node_ptr = curr_node_ptr;
			curr_node_ptr = oms_ptree_node_stack_access (entry_index);

			if (prev_node_ptr == curr_node_ptr->children_ptr)
				{
				/* We found our node.									*/
				/* Print a new line and the necessary number of spaces.	*/
				printf ("\n\n%*s", entry_index->stack_size * 8, "");

				/* Push the right child into the stack.					*/
				curr_node_ptr = curr_node_ptr->children_ptr + 1;
				oms_ptree_node_stack_push (entry_index, curr_node_ptr);

				/* Break out of the inner loop.							*/
				break;
				}
			else
				{
				/* Keep moving up the stack.							*/
				curr_node_ptr = oms_ptree_node_stack_pop (entry_index);
				}
			}
		}

	/* Print a final new line.											*/
	printf ("\n\n");

	FOUT;
	}

DLLEXPORT void
oms_ptree_values_print (OmsT_Ptree* table_ptr)
	{
	int					i, num_values;
	OmsT_Ptree_Entry*	ith_entry_ptr;
	OmsT_Ptree_Address	ith_address;
	char				addr_str [OMSC_PTREE_MAX_ADDR_STR_LEN];

	/** Print all the values stored in a Ptree.							**/
	/** TODO: Allow users to specify a print proc.						**/

	FIN (oms_ptree_values_print (table_ptr));

	/* Get the number of entries.										*/
	num_values = oms_ptree_size (table_ptr);

	/* Loop through each entry.											*/
	for (i = 0; i < num_values; i++)
		{
		/* Access the ith entry.										*/
		ith_entry_ptr = oms_ptree_entry_access (table_ptr, i);

		/* Get the address of the entry.								*/
		ith_address = (OmsT_Ptree_Address) (ith_entry_ptr + 1);

		/* Convert the address and length to a string.					*/
		oms_ptree_address_print (addr_str, ith_address, table_ptr->addr_length,
			ith_entry_ptr->prefix_len);

		/* Print the address and value.									*/
		printf ("%s 0x%x\n", addr_str, (unsigned int) ith_entry_ptr->src_obj_ptr);
		}

	FOUT;
	}

DLLEXPORT const void*
oms_ptree_entry_address_get (const OmsT_Ptree_Entry* entry_ptr)
	{
	/** Return the address stored in an OmsT_Ptree_Entry structure.		**/
	/** Note that the return type is const since we don't want the user	**/
	/** to modify this address.											**/
	FIN (oms_ptree_entry_address_get (entry_ptr));
	
	FRET ((const void*) (entry_ptr + 1));
	}

DLLEXPORT int
oms_ptree_entry_prefix_len_get (const OmsT_Ptree_Entry* entry_ptr)
	{
	/** Returns the prefix length of the an entry.						**/

	FIN (oms_ptree_entry_prefix_len_get (entry_ptr));

	FRET (entry_ptr->prefix_len);
	}

DLLEXPORT void*
oms_ptree_entry_src_obj_get (OmsT_Ptree_Entry* entry_ptr)
	{
	/** Returns the source object of a given entry.						**/

	FIN (oms_ptree_entry_src_obj_get (entry_ptr));

	FRET (entry_ptr->src_obj_ptr);
	}

DLLEXPORT void
oms_ptree_entry_src_obj_set (OmsT_Ptree_Entry* entry_ptr, void* src_obj_ptr)
	{
	/** Sets the source object of a given entry.						**/

	FIN (oms_ptree_src_obj_set (entry_ptr, src_obj_ptr));

	entry_ptr->src_obj_ptr = src_obj_ptr;

	FOUT;
	}

DLLEXPORT void
oms_ptree_entry_destroy (OmsT_Ptree_Entry* entry_ptr, OmsT_Ptree_Entry_Src_Obj_Free_Proc destroy_proc,
	void* state_ptr)
	{
	/** Frees the memory allocated with a given OmsT_Ptree_Entry		**/
	/** structure. The given destroy_proc is used to free the memory	**/
	/** associated with the source object of this entry.				**/

	FIN (oms_ptree_entry_destroy (entry_ptr, destroy_proc));

	/* First call the destory proc on the src object.					*/
	(*destroy_proc) (entry_ptr->src_obj_ptr, state_ptr);

	/* Now free the memory allocated to the structure itself.			*/
	prg_mem_free (entry_ptr);

	FOUT;
	}

DLLEXPORT void
oms_ptree_clear (OmsT_Ptree* ptree_ptr, OmsT_Ptree_Entry_Src_Obj_Free_Proc destroy_proc,
	void* state_ptr)
	{
	/** Remove all elements from the tree. If the destroy_proc argument	**/
	/** is not NIL, the memory allocated to the entries also will be	**/
	/** deallocatd.														**/

	FIN (oms_ptree_clear (ptree_ptr, destroy_proc, state_ptr));

	/* Call the destroy function for the root node.						*/
	/* This would free the memory allocated to the entire tree structure*/
	oms_ptree_node_destroy (&(ptree_ptr->root), destroy_proc, state_ptr);

	/* Reset the root node.												*/
	ptree_ptr->root.skip_len		= 0;
	ptree_ptr->root.num_routes		= 0;
	ptree_ptr->root.routes.route_ptr= PRGC_NIL;
	ptree_ptr->root.children_ptr	= PRGC_NIL;

	/* Set the number of entries in the tree to 0.						*/
	ptree_ptr->num_entries			= 0;

	/* Reset the curr_entry_index.										*/
	if (ptree_ptr->retain_entry_index && (OMSC_PTREE_ENTRY_INDEX_INVALID != ptree_ptr->curr_entry_index))
		{
		oms_ptree_entry_index_init (ptree_ptr->curr_entry_index);
		}

	/* Reset the current position in the ptree.							*/
	ptree_ptr->curr_position = -1;

	FOUT;
	}

DLLEXPORT void
oms_ptree_destroy (OmsT_Ptree* table_ptr, OmsT_Ptree_Entry_Src_Obj_Free_Proc destroy_proc,
	void* state_ptr)
	{
	/** Free the memory allocated to the entire tree. If the			**/
	/** destroy_proc argument is not NIL, the memory allocated to the	**/
	/** entries also will be deallocated.								**/

	FIN (oms_ptree_destroy (table_ptr, destroy_proc, state_ptr));

	/* Call the destroy function for the root node.						*/
	/* This would free the memory allocated to the entire tree structure*/
	oms_ptree_node_destroy (&(table_ptr->root), destroy_proc, state_ptr);

	/* Free the memory allocated to the curr_entry_index.				*/
	if (table_ptr->retain_entry_index && (PRGC_NIL != table_ptr->curr_entry_index))
		{
		oms_ptree_entry_index_destroy (table_ptr->curr_entry_index);
		}

	/* Free the memory allocated to the OmsT_Ptree structure itself.	*/
	prg_mem_free (table_ptr);

	FOUT;
	}
DLLEXPORT void
oms_ptree_prg_mem_free (void* entry_ptr, void* PRG_ARG_UNUSED (state_ptr))
	{
	/** Wrapper to prg_mem_free that can be used as a destroy_proc.		**/

	FIN (oms_ptree_prg_mem_free (entry_ptr, state_ptr));

	/* Free the memory using prg_mem_free.								*/
	prg_mem_free (entry_ptr);

	FOUT;
	}
