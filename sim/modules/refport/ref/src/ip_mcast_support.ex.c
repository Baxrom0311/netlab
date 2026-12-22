/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_mcast_support.ex.c (9496 bytes, 272 lines). Not our work. Used under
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

/* ip_mcast_support.ex.c: External code for IP multicast package. */

/***** Includes *****/
#include <opnet.h>

/* IP specific header files */
#include <ip_mcast_support.h>

/* Internal functions.				*/
void					inet_mcast_addr_info_add (List* list_ptr, InetT_Address ip_grp_addr, int ip_intf, int app_port);
void					inet_mcast_addr_info_delete (List* list_ptr, InetT_Address ip_grp_addr, int ip_intf, int app_port);
InetT_Mcast_Addr_Info *	inet_mcast_addr_info_alloc (void);
void					inet_mcast_addr_info_dealloc (InetT_Mcast_Addr_Info* mcast_addr_info_ptr);

/***** IP Multicast Extensions *****/
void
Inet_Address_Multicast_Register (InetT_Address addr, int ip_intf, int app_port, IpT_Rte_Module_Data* iprmd_ptr)
	{
	char					addr_str [INETC_ADDR_STR_LEN];
	char					err_msg [512];
	InetT_Mcast_Addr_Info*	mcast_addr_info_ptr;

	/** Register a node to accept the given multicast address on the given 	**/
	/** IP interface by adding it to the multicast address list of the node	**/
	FIN (Inet_Address_Multicast_Register (addr, ip_intf, app_port, node_objid));

	/* First make sure that the address we want to register is indeed a valid class D address. */
	if (!inet_address_is_multicast (addr))
		{
		/* Generate an error message. */
		inet_address_print (addr_str, addr);
		
		sprintf (err_msg, "Unable to register (%s) as a multicast address.  Not a class D address.",
			addr_str);
		op_prg_odb_print_minor (err_msg, OPC_NIL);

		FOUT;
		}

	/* If the multicast address is not already registered for the given IP interface, register it*/
	/* If this application port is not already registered on this multicast address, register it */
	if ((mcast_addr_info_ptr = inet_mcast_addr_info_get (iprmd_ptr->mcast_addr_list_ptr, addr, ip_intf, app_port)) == OPC_NIL)
		{
		/** The multicast address is not registered for the IP interface **/

		/* Register the multicast address for the given IP interface */
		inet_mcast_addr_info_add (iprmd_ptr->mcast_addr_list_ptr, addr, ip_intf, app_port);
		}

	FOUT;
	}	


void
Inet_Address_Multicast_Deregister (InetT_Address addr, int ip_intf, int app_port, IpT_Rte_Module_Data* iprmd_ptr)
	{
	/** Deregister the multicast address on the given IP interface by	**/
	/** removing it from the IP module's multicast address list.		**/
	FIN (Inet_Address_Multicast_Deregister (addr, ip_intf, app_port, node_objid));

	/* Deregister the mulitcast address for the interface	*/
	inet_mcast_addr_info_delete (iprmd_ptr->mcast_addr_list_ptr, addr, ip_intf, app_port);

	FOUT;
	}


InetT_Mcast_Addr_Info*
inet_mcast_addr_info_get (List* list_ptr, InetT_Address ip_grp_addr, int ip_intf, int app_port)
	{
	InetT_Mcast_Addr_Info*		mcast_addr_info_ptr;
	int							i;
	int							num_elems;

	/** Locates the InetT_Mcast_Addr_Info data structure for the given IP group	**/
	/** address and IP interface in the given list, and returns a pointer to it	**/
	/** If the data structure is not found, return OPC_NIL						**/
	FIN (inet_mcast_addr_info_get (list_ptr, ip_grp_addr, ip_intf, app_port));

	/* Determine the number of elements in the list	*/
	num_elems = op_prg_list_size (list_ptr);

	/* Traverse through the list to locate the data structure of interest	*/
	for (i = 0; i < num_elems; i++)
		{
		/* Access the ith element from the list	*/
		mcast_addr_info_ptr = (InetT_Mcast_Addr_Info *) op_prg_list_access (list_ptr, i);

		/* Check if we have a match.				*/
		if (((app_port == mcast_addr_info_ptr->app_port) || (app_port == IP_MCAST_NO_PORT)) &&
			((ip_intf  == mcast_addr_info_ptr->ip_intf)  || (mcast_addr_info_ptr->ip_intf  == IP_MCAST_ALL_INTFS)) &&
			(inet_address_equal (ip_grp_addr, mcast_addr_info_ptr->ip_grp_addr)))
			{
			/** We found the element we are interested in **/
			FRET (mcast_addr_info_ptr);
			}
		}

	/* We didn't find the data structure we are interested	*/
	/* in the list. Return OPC_NIL							*/
	FRET (OPC_NIL);
	}


void
inet_mcast_addr_info_add (List* list_ptr, InetT_Address ip_grp_addr, int ip_intf, int app_port)
	{
	InetT_Mcast_Addr_Info*		mcast_addr_info_ptr;

	/** Creates and adds the InetT_Mcast_Addr_Info data structure for the	**/
	/** given IP group address and IP interface in the given list		**/
	FIN (inet_mcast_addr_info_add (list_ptr, ip_grp_addr, ip_intf, app_port));

	/* Allocate memory for InetT_Mcast_Addr_Info data structure	*/
	mcast_addr_info_ptr = inet_mcast_addr_info_alloc ();

	/* Set the fields of this data structure	*/
	mcast_addr_info_ptr->ip_grp_addr = inet_address_copy (ip_grp_addr);
	mcast_addr_info_ptr->ip_intf = ip_intf;
	
	/* Set the field of this data structure for app_port */
	mcast_addr_info_ptr->app_port = app_port;

	/* Add the data structure to the given list	*/
	op_prg_list_insert (list_ptr, mcast_addr_info_ptr, OPC_LISTPOS_TAIL);

	FOUT;
	}


void
inet_mcast_addr_info_delete (List* list_ptr, InetT_Address ip_grp_addr, int ip_intf, int app_port)
	{
	InetT_Mcast_Addr_Info*		mcast_addr_info_ptr;
	int							num_elems;
	int							i;
	char						warn_str [512];
	char						addr_str [IPC_ADDR_STR_LEN];

	/** Deletes the InetT_Mcast_Addr_Info data structure for the given IP group	**/
	/** address and IP interface from the given list							**/
	FIN (inet_mcast_addr_info_delete (list_ptr, ip_grp_addr, ip_intf, app_port));

	/* Determine the length number of element in the list */
	num_elems = op_prg_list_size (list_ptr);

	/* Traverse through the list to locate the	*/
	/* data structure of interest				*/
	for (i=0; i<num_elems; i++)
		{
		/* Access the ith element from the list */
		mcast_addr_info_ptr = (InetT_Mcast_Addr_Info *) op_prg_list_access (list_ptr, i);

		/* If the application port doesn't matter, then deregister the		*/
		/* address, regardless of what port it is registered with.			*/
		if (app_port == IP_MCAST_NO_PORT)
			{
			/* Check if this is the element we need to remove */
			if (inet_address_equal (ip_grp_addr, mcast_addr_info_ptr->ip_grp_addr)
					&& (ip_intf == mcast_addr_info_ptr->ip_intf))
				{
				/** We found the element we are interest in **/

				/* Break from the loop */
				break;
				}			
			}
		/* If the application port does matter, then only deregister the	*/
		/* address and the corresponding application port.					*/
		else
			{
			/* Check if this is the element we need to remove */
			if (inet_address_equal (ip_grp_addr, mcast_addr_info_ptr->ip_grp_addr)
					&& (ip_intf == mcast_addr_info_ptr->ip_intf)
					&& (app_port == mcast_addr_info_ptr->app_port))
				{
				/** We found the element we are interest in **/

				/* Break from the loop */
				break;
				}
			}
		}

	/* Sanity check	*/
	if (i == num_elems)
		{
		/** The InetT_Mcast_Addr_Info data structure for the given IP group	**/
		/** address and IP interface doesn't exist in the given list		**/


		/* Report a warning message and return */
		inet_address_print (addr_str, ip_grp_addr);
		sprintf (warn_str, "the IP group address, %s, and IP interface, %d", addr_str, ip_intf);
		op_prg_odb_print_major ("Warning in ip_addr_v4: ", "Trying to delete InetT_Mcast_Addr_Info data structure for",
			warn_str, "from the given list, but the data structure doesn't exist in the list", OPC_NIL);
		}
	else
		{
		/* Remove the data structure from the list */
		mcast_addr_info_ptr = (InetT_Mcast_Addr_Info *)op_prg_list_remove (list_ptr, i);

		/* Deallocate memory for the data structure */
		inet_mcast_addr_info_dealloc (mcast_addr_info_ptr);
		}

	FOUT;
	}


InetT_Mcast_Addr_Info*
inet_mcast_addr_info_alloc (void)
	{
	static Boolean			mcast_addr_info_pmo_defined = OPC_FALSE;
	static Pmohandle		mcast_addr_info_pmh;
	InetT_Mcast_Addr_Info*	mcast_addr_info_ptr;

	/** Allocates memory from a pooled memory for InetT_Mcast_Addr_Info	**/
	/** data structures and returns a pointer to it						**/
	FIN (inet_mcast_addr_info_alloc (void));

	/* Define a pooled memory object for InetT_Mcast_Addr_Info	*/
	/* data structure, if it is not yet defined					*/
	if (mcast_addr_info_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		mcast_addr_info_pmo_defined = OPC_TRUE;

		/* Defined a pooled memory for InetT_Mcast_Addr_Info data structures */
		mcast_addr_info_pmh = op_prg_pmo_define ("InetT_Mcast_Addr_Info data structures",
								sizeof (InetT_Mcast_Addr_Info), 100);
		}

	/* Allocate memory for the data structure from the pool */
	mcast_addr_info_ptr = (InetT_Mcast_Addr_Info *) op_prg_pmo_alloc (mcast_addr_info_pmh);

	/* Check if memory has been allocated */
	if (mcast_addr_info_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		op_sim_end ("Error in ip_addr_v4:", "Could not allocated memory for the InetT_Mcast_Addr_Info",
				"data structure from the pooled memory", OPC_NIL);
		}

	/* Return a pointer to the allocated memory */
	FRET (mcast_addr_info_ptr);
	}


void
inet_mcast_addr_info_dealloc (InetT_Mcast_Addr_Info* mcast_addr_info_ptr)
	{
	/** Deallocates memory for the given InetT_Mcast_Addr_Info data structure **/
	FIN (inet_mcast_addr_info_dealloc (mcast_addr_info_ptr));

	/* Deallocate the memory */
	op_prg_mem_free (mcast_addr_info_ptr);

	FOUT;
	}


