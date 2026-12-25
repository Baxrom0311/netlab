/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/mpls/mpls_lib_support.ex.c (77138 bytes, 2182 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1986-2008       */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*    7255 Woodmont Avenue			    */
/*       Bethesda, MD, U.S.A.       	*/
/*       All Rights Reserved.           */
/****************************************/
#include	<stdlib.h>
#include 	<opnet.h>
#include 	<mpls_support.h>
#include 	<mpls_path_support.h>
#include 	<oms_tan.h>
#include	<oms_ext_file_support.h>
#include	<oms_rr.h>

static void
mpls_associate_bypass_tunnel_nhlfe_with_primary_lsp (IpT_Rte_Module_Data* ip_module_data_ptr, MplsT_NHLFE* bt_nhlfe_ptr);

/**********LIB functions****************/
MPLS_EXPORT void
mpls_new_label_allocate_static (MplsT_Label_Space_Handle label_space_handle, MplsT_Label static_label)
	{
	MplsT_Label_Info*	label_info_ptr = OPC_NIL;
	 
	/* This function allocates static labels */
	FIN (mpls_new_label_allocate_static (MplsT_Label_Space_Handle label_space_handle, MplsT_Label static_label));
	 
	label_space_handle->next_available_max_label++;
	
	if (static_label > prg_vector_size (label_space_handle->ilm_table_ptr))
		{
		/* Label is bigger then the size of the ilm table so insert more labels	*/
		/* Insert the newly initiated list of NHLFE bindings in the ILM table 	*/
		prg_vector_insert (label_space_handle->ilm_table_ptr, label_info_ptr,  
													PRGC_VECTOR_INSERT_POS_TAIL);
		
		/* Call the same function again to insert more labels 					*/
		mpls_new_label_allocate_static (label_space_handle, static_label);
		}
	else
		{
		/* Create new label info structure */
		label_info_ptr = (MplsT_Label_Info*) op_prg_mem_alloc (sizeof (MplsT_Label_Info)); 
		label_info_ptr->nhlfe_lptr = op_prg_list_create ();
		label_info_ptr->fec = MplsC_Uninitialized_FEC;
		label_info_ptr->label = static_label;			
	
		/* Insert the newly initiated list of NHLFE bindings in the ILM table */
		prg_vector_insert (label_space_handle->ilm_table_ptr, label_info_ptr,  
													PRGC_VECTOR_INSERT_POS_TAIL);
		}

	FOUT;
	}

MPLS_EXPORT MplsT_Label_Space_Handle
mpls_label_space_create ()
	{
	MplsT_Label_Space* 	new_label_space_ptr = OPC_NIL;
	int					st_label_count;
	
	/** This function creates a label space */
	FIN (mpls_label_space_create ());
	
	/* Allocate memory for the new label space */
	new_label_space_ptr = (MplsT_Label_Space*) op_prg_mem_alloc (sizeof (MplsT_Label_Space));
	
	/* Create FLM lookup table */
	new_label_space_ptr->flm_table_ptr = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, 1000);
	
	/* Create ILM lookup table */
	new_label_space_ptr->ilm_table_ptr = prg_vector_create (0 /* Initial size is 0 - Empty Vector */,
	   														OPC_NIL, OPC_NIL);
	
	/* Create NHLFE lookup table */
	new_label_space_ptr->nhlfe_table_ptr = prg_vector_create (0, OPC_NIL, OPC_NIL);
   	
	/* Create a list which will store indexes of freed labels */
	new_label_space_ptr->freed_labels_lptr = op_prg_list_create ();
	
	/* Preallocate space for the static label space */
	for (st_label_count = 0; st_label_count < (MPLSC_MAX_RESERVED_LABEL + 1); st_label_count++)
		{
		mpls_new_label_allocate_static (new_label_space_ptr, st_label_count);
		}
		
	/* Initialize the index of next available label */
	new_label_space_ptr->next_available_max_label = MPLSC_MAX_RESERVED_LABEL + 1;
	
	FRET (new_label_space_ptr);
	}


MPLS_EXPORT MplsT_Label
mpls_new_label_allocate (MplsT_Label_Space_Handle label_space_handle)
   {
   MplsT_Label*			reused_label_ptr = OPC_NIL;
   MplsT_Label			new_label;
   MplsT_Label_Info*	label_info_ptr = OPC_NIL;
   
   /* This function allocates a new label, it either takes it from a list */
   /* of reusable labels and creates a new label entry.					  */
   FIN (mpls_new_label_allocate (MplsT_Label_Space_Handle label_space_handle));  
      
   /* Check whether any labels can be reused */
   if (op_prg_list_size (label_space_handle->freed_labels_lptr) > 0)
	   {
	   /* Get the first available label from the top of the list */
	   reused_label_ptr = (int*) op_prg_list_remove (label_space_handle->freed_labels_lptr, 
		   											OPC_LISTPOS_HEAD);	   
	   
	   /* Set new label */
	   new_label = *reused_label_ptr;
	   
	   /* Free memory */
	   op_prg_mem_free (reused_label_ptr);
	  
	   /* Lookup up an entry located under reused label index in ILM table */
	   label_info_ptr =  (MplsT_Label_Info*) prg_vector_access (label_space_handle->ilm_table_ptr, new_label);	   	   
	   }
   else
	   {
	   /* We are adding labels sequentially, get the next  */
	   /* available label.								   */
	   new_label = label_space_handle->next_available_max_label;
	   
	   /* Increment the index of the next available label */
	   label_space_handle->next_available_max_label++;
	   }
   
   /* Create a list which will hold the set of NHLFE mapped */
   /* to this label.										*/
   if (label_info_ptr == OPC_NIL)
	   {
	   /* Allocate memory for the label info structure */
	   label_info_ptr = (MplsT_Label_Info*) op_prg_mem_alloc (sizeof (MplsT_Label_Info)); 
	   label_info_ptr->nhlfe_lptr = op_prg_list_create ();
	   label_info_ptr->fec = MplsC_Uninitialized_FEC;
	   label_info_ptr->label = new_label;
	   
	   /* Insert the newly initiated list of NHLFE bindings in the ILM table */
	   prg_vector_insert (label_space_handle->ilm_table_ptr, label_info_ptr, 
		   								PRGC_VECTOR_INSERT_POS_TAIL); 
	   
	   }

   FRET (new_label);
   }
	   

MPLS_EXPORT void
mpls_new_fec_allocate (MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec)
	{
	MplsT_Label_Info*	label_info_ptr;
	void*				dummy_argument;	
	
	/** This function creates a new entry in the FLM table */
	FIN (mpls_new_fec_allocate (MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec));	
	
	/* Allocate memory for the fec info structure */
	label_info_ptr = (MplsT_Label_Info*) op_prg_mem_alloc (sizeof (MplsT_Label_Info));
	
	/* Create a list which will hold the set of NHLFE mapped */
	/* to this FEC.											 */
	label_info_ptr->nhlfe_lptr = op_prg_list_create ();	

	/* Set the fec insde the binding now */
	label_info_ptr->fec = mpls_lib_support_fec_copy_create (fec);
   			
	/* Insert new fec entry in the hash table */
	prg_string_hash_table_item_insert (label_space_handle->flm_table_ptr, 
									  fec, label_info_ptr, &dummy_argument);
		
	FOUT;
	}


MPLS_EXPORT MplsT_Label_Info*
mpls_fec_binding_from_flm_remove (MplsT_Label_Space_Handle label_space_handle, 
	MplsT_FEC fec)
	{
	MplsT_Label_Info*		label_info_ptr = OPC_NIL; 
	/* Removes the fec binding from the FLM. It     */
	/* returns it for in-depth cleanup/deallocation */
	/* Note that a similar remove operation cannot  */
	/* be done in the FLM table, because the latter */
	/* is a vector: removal of elements may upset   */
	/* indexing. 									*/
	
	FIN (mpls_fec_binding_from_flm_remove (label_space_handle, fec)); 
	
	if (label_space_handle != OPC_NIL)
		{
		label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_remove (label_space_handle->flm_table_ptr, fec); 		
		}

	FRET (label_info_ptr); 
	}


MPLS_EXPORT void
mpls_label_to_fec_bind (MplsT_Label_Space_Handle label_space_handle, MplsT_Label label, MplsT_FEC fec)
	{
	MplsT_Label_Info*	label_info_ptr;
	
	/** This function creates a binding between a FEC and a given label **/ 
	FIN (mpls_label_to_fec_bind (MplsT_Label_Space_Handle label_space_handle, MplsT_Label label, MplsT_Fec fec));
	
	/* Lookup the FEC in FLM hash table */
	label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, fec);
		
	/* Bind the label to the fec */
	label_info_ptr->label = label;
			
	/* In addition, we need to create a binding between a label entry */
	/* in ILM table and a FEC, so we can perform reverse lookup.	  */	
	label_info_ptr =  (MplsT_Label_Info*) prg_vector_access (label_space_handle->ilm_table_ptr, label);
	
	/* Set the fec value of the label_info_ptr */
	/* The fecs in the FLM and ILM binding are */
	/* separate copies, in order to allow inde-*/
	/* pendent de-allocation of these bindings */
	label_info_ptr->fec = mpls_lib_support_fec_copy_create (fec);
	
	FOUT;
	}

MPLS_EXPORT void
mpls_fec_to_traffic_trunk_bind (MplsT_Label_Space_Handle label_space_handle,
								MplsT_FEC fec, MplsT_TT_Instance* traffic_trunk_inst_ptr)
	{
	MplsT_Label_Info*		label_info_ptr = OPC_NIL;
	void*					dummy_argument = OPC_NIL;
	
	/** This procedure will bind the FEC to the traffic trunk 	**/
	/** The traffic trunk primarily characterizes the traffic	**/
	/** aggregate that flows through it. An instance of the 	**/
	/** traffic trunk is created for each binding. The trunk	**/
    /** characteristics are shared from the common location		**/
	/** - the oms_database - Each instance of the traffic trunk **/
	/** holds other information token count etc to check the 	**/
	/** conformance of the traffic to the trunk characteristics **/
	FIN (mpls_fec_to_traffic_trunk_bind (MplsT_Label_Space_Handle, MplsT_FEC, MplsT_Traffic_Trunk));
	
	/* Get the binding info based on the FEC					*/
	label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, 
																		fec);

	/* Attempt to associate										*/	
	if (label_info_ptr != OPC_NIL)
		{
		/* Associtate the traffic trunk information to the FEC	*/
		label_info_ptr->traffic_trunk_instance_ptr = traffic_trunk_inst_ptr; 
		prg_string_hash_table_item_insert (label_space_handle->flm_table_ptr, fec, label_info_ptr, &dummy_argument);
		}
	
	FOUT;
	}

MPLS_EXPORT int
mpls_nhlfe_bind	(MplsT_Label_Space_Handle label_space_handle,
				int	binding_type, MplsT_Label label, MplsT_FEC fec,
				int	nhlfe_index, double weight)
	{
	MplsT_Label_Info*	label_info_ptr = OPC_NIL;
	MplsT_NHLFE_Info*	nhlfe_info_ptr = OPC_NIL;
	MplsT_NHLFE_Info*	temp_nhlfe_entry = OPC_NIL;
	MplsT_NHLFE*		nhlfe_ptr = OPC_NIL;
	double				total_size = 0;
	int					nhlfe_list_size;
	int					nhlfe_count;
	MplsT_FEC			copy_fec_str = OPC_NIL;
	
	/** This function creates a binding between anh NHLFE and either a fec or a label */
	FIN (mpls_nhlfe_bind	(MplsT_Label_Space_Handle label_space_handle,
							int	binding_type, MplsT_Label label, MplsT_FEC fec,
							int	nhlfe_index, double weight));

	/* Find appropriate label info structure, depending	*/
	/* on whether this is a label or fec binding.		*/	
	if (binding_type == Bind_NHLFE_To_Label)
		label_info_ptr =  (MplsT_Label_Info*) prg_vector_access (label_space_handle->ilm_table_ptr, label);		
	else
		label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, fec);
		
	
	/* Check for the validity of the label */
	if (label_info_ptr != OPC_NIL)
		{	
		/* Create an NHLFE binding structure */
		nhlfe_info_ptr = (MplsT_NHLFE_Info*) op_prg_mem_alloc (sizeof (MplsT_NHLFE_Info));
		nhlfe_info_ptr->nhlfe_index = nhlfe_index;
		nhlfe_info_ptr->weight = weight;
		nhlfe_info_ptr->original_weight = weight;

		/* Set the objid in NHLFE info object */
		nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, nhlfe_index);
		
		nhlfe_info_ptr->lsp_objid = nhlfe_ptr->lsp_objid;
		strcpy (nhlfe_info_ptr->lsp_name, nhlfe_ptr->lsp_name);

		/* Store the FEC this NHLFE is being used for. This is a back-pointer */
		/* that will be used to access the list of other NHLFE;s used for the */
		/* the same FEC. Needed to re-assign weights						  */
		if (fec != OPC_NIL)
			{
			/* Does the list exist											   */
			if (nhlfe_ptr->fec_lptr == OPC_NIL)
				nhlfe_ptr->fec_lptr = op_prg_list_create ();
			
			/* Insert the fec into the fec list									*/
			copy_fec_str = mpls_lib_support_fec_copy_create (fec);
			op_prg_list_insert (nhlfe_ptr->fec_lptr, copy_fec_str, OPC_LISTPOS_HEAD);
			}
		
		/* Make sure the list of NHLFEs is allocated */
		/* before insertion proceeds. 			     */
		if (label_info_ptr->nhlfe_lptr == OPC_NIL)
			{
			label_info_ptr->nhlfe_lptr = op_prg_list_create (); 
			}
		
		/* Insert NHLFE binding information into the set of bound NHLFEs */
		op_prg_list_insert (label_info_ptr->nhlfe_lptr, nhlfe_info_ptr, OPC_LISTPOS_TAIL);
	
		/* Below we normalize the weights of NHLFEs in the list */
		nhlfe_list_size = op_prg_list_size (label_info_ptr->nhlfe_lptr);
	
		/* Loop through all entries and find the combined size */
		/* Do not count backup LSPs.						   */
		for (nhlfe_count = 0; nhlfe_count < nhlfe_list_size; nhlfe_count++)
			{
			temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (label_info_ptr->nhlfe_lptr, 
																		nhlfe_count);
			
			if (temp_nhlfe_entry->weight >= 0)
				total_size += temp_nhlfe_entry->original_weight; 
			}
	
		/* Now normalize all weights by the total size */
		for (nhlfe_count = 0; nhlfe_count < nhlfe_list_size; nhlfe_count++)
			{
			temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (label_info_ptr->nhlfe_lptr, 
																		nhlfe_count);					
			
			if (temp_nhlfe_entry->weight >= 0)
				temp_nhlfe_entry->weight = temp_nhlfe_entry->original_weight/total_size; 
			}
		}
			
	FRET (nhlfe_index);
	}

MPLS_EXPORT int
mpls_nhlfe_into_label_space_insert (MplsT_Label_Space_Handle label_space_handle, MplsT_NHLFE* nhlfe_ptr)
	{
	int 			nhlfe_index 	= -1;
	int				num_nhlfes 		= -1; 
	MplsT_NHLFE*	cur_nhlfe_ptr	= OPC_NIL; 
	
	/** This function inserts an NHLFE inside a label space **/
	FIN (mpls_nhlfe_into_label_space_insert (label_space_handle, nhlfe_ptr)); 
	
	num_nhlfes = prg_vector_size (label_space_handle->nhlfe_table_ptr); 
	
	for (nhlfe_index = 0; nhlfe_index < num_nhlfes; nhlfe_index++)
		{
		cur_nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, nhlfe_index); 
		
		if (cur_nhlfe_ptr == OPC_NIL)
			{
			/* This is an index in the vector that was */
			/* used previously and now it is free.     */
			/* Insert here and return index. 		   */
			prg_vector_remove (label_space_handle->nhlfe_table_ptr, nhlfe_index); 
			prg_vector_insert (label_space_handle->nhlfe_table_ptr, nhlfe_ptr, nhlfe_index); 
			
			FRET (nhlfe_index);
			}
		}
	
	/* If we reach here, it means we have not found a place  */
	/* in the middle of the vector to reuse. Use a new place */
	/* at the end. Calculate the insertion index accordingly */
	nhlfe_index = prg_vector_size (label_space_handle->nhlfe_table_ptr);
	prg_vector_insert (label_space_handle->nhlfe_table_ptr, nhlfe_ptr,
											PRGC_VECTOR_INSERT_POS_TAIL);
	
	FRET (nhlfe_index); 
	}


/* Replaced this simple version of inserting NHLFEs into a label space by one */
/* that exploits "holes" (OPC_NIL elements) in the vector [nhlfe_table_ptr]   */
#if 0
MPLS_EXPORT int 
mpls_nhlfe_into_label_space_insert (MplsT_Label_Space_Handle label_space_handle, MplsT_NHLFE* nhlfe_ptr)
	{
	int						nhlfe_index = -1;
		
	/** This function inserts an NHLFE inside a label space **/
	FIN (mpls_nhlfe_into_label_space_insert (MplsT_NHLFE* nhlfe_ptr));
	
	/* Calculate the new index */
	nhlfe_index = prg_vector_size (label_space_handle->nhlfe_table_ptr);
	
	/* Insert the new NHLFE in the NHLFE table */
	prg_vector_insert (label_space_handle->nhlfe_table_ptr, nhlfe_ptr,
											PRGC_VECTOR_INSERT_POS_TAIL);

	FRET (nhlfe_index);
	}
#endif


MPLS_EXPORT int
mpls_nhlfe_to_label_bind   (MplsT_Label_Space_Handle label_space_handle,
						    MplsT_Label label, int nhlfe_index)
	{			
	/** This function creates a binding between a label and **/
	/** an NHLFE.											**/
	FIN (mpls_nhlfe_to_label_bind   (MplsT_Label_Space_Handle label_space_handle,
						   MplsT_Label label, int	nhlfe_index));
					
	/* Create a binding between a label and an NHLFE */
	nhlfe_index = mpls_nhlfe_bind	(label_space_handle, Bind_NHLFE_To_Label, 
									 label, OPC_NIL, nhlfe_index, 1);
	
	FRET (nhlfe_index);
	}


MPLS_EXPORT int
mpls_nhlfe_to_fec_bind   (MplsT_Label_Space_Handle label_space_handle,
						  MplsT_FEC fec, int nhlfe_index, double weight)
	{		
	/** This function creates a binding between a FEC and   **/
	/*  an NHLFE.											**/
	FIN (mpls_nhlfe_to_fec_bind   (MplsT_Label_Space_Handle label_space_handle,
								  OPC_NIL, MplsT_FEC fec, int nhlfe_index, double weight));	
	
	/* Create a binding between a label and an NHLFE */
	nhlfe_index = mpls_nhlfe_bind	(label_space_handle, Bind_NHLFE_To_FEC, 
									 OPC_NIL, fec, nhlfe_index, weight);
	
	FRET (nhlfe_index);
	}

MPLS_EXPORT MplsT_NHLFE*
mpls_nhlfe_from_intf_fec_find (MplsT_Label_Space_Handle label_space_handle, 
	int iface_index, MplsT_FEC fec)
	{
	MplsT_Label_Info*		label_info_ptr	 	= OPC_NIL;
	MplsT_NHLFE*			nhlfe_ptr 			= OPC_NIL; 
	int						num_nhlfes			= 0; 
	int						nhlfe_index			= -1; 
	MplsT_NHLFE_Info*	    nhlfe_info_ptr 		= OPC_NIL; 
	
	/* This function returns the NHLFE that corresponds to the given fec */
	/* inside the label space corrresponding to an outgoing interface.   */
	/* The function is used by LDP (not CR-LDP) to find the right NHLFE  */
	/* to set the outgoing label from a label mapping response that came */
	/* on a particular interface. 										 */
	FIN (mpls_nhlfe_from_intf_fec_find (label_space_handle, iface_index, fec)); 
	
	/* Check for the validity of the collection of NHLFEs in this label space*/
	if ((label_space_handle->nhlfe_table_ptr != OPC_NIL) && 
		(prg_vector_size (label_space_handle->nhlfe_table_ptr) > 0))
		{
		/* Lookup the FEC in FLM hash table */
		label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, fec);
		
		/* Check for the validity of the label */
		if (label_info_ptr != OPC_NIL)
			{
			/* Among all the NHLFEs available for this fec, select the */
			/* NHLFE whose outgoing interface is the given iface_index */
			num_nhlfes = op_prg_list_size (label_info_ptr->nhlfe_lptr); 
			for (nhlfe_index = 0; nhlfe_index < num_nhlfes; nhlfe_index ++)
				{
				nhlfe_info_ptr 	= (MplsT_NHLFE_Info*) op_prg_list_access (label_info_ptr->nhlfe_lptr, nhlfe_index); 
				nhlfe_ptr 		= (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, 
					nhlfe_info_ptr->nhlfe_index); 
				
				if ((nhlfe_ptr != OPC_NIL) && (nhlfe_ptr->outgoing_interface == iface_index))
					break; 
				}
			
			if (nhlfe_index == num_nhlfes)
				nhlfe_ptr = OPC_NIL; /* No NHLFE found */
			}
		}
	
	FRET (nhlfe_ptr); 
	}


MPLS_EXPORT MplsT_NHLFE*
mpls_nhlfe_from_fec_find (MplsT_Label_Space_Handle label_space_handle,
								MplsT_FEC fec, MplsT_TT_Instance** tt_instance_pptr) 								
	{
	MplsT_Label_Info*		label_info_ptr = OPC_NIL;
	MplsT_NHLFE*			nhlfe_ptr = OPC_NIL;
	int						nhlfe_index = -1;	
	
	/** This function returns an index of the NHLFE which is chosen **/
	/** from the set of NHLFEs by a user specified function.		**/
	FIN (mpls_nhlfe_from_fec_find (MplsT_Label_Space_Handle label_space_handle,
								MplsT_FEC fec));
	
	/* Check for the validity of Vector		*/
	if ((label_space_handle->nhlfe_table_ptr != OPC_NIL) && 
		(prg_vector_size (label_space_handle->nhlfe_table_ptr) > 0))
		{
		/* Lookup the FEC in FLM hash table */
		label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, fec);
		
		/* Check for the validity of the label */
		if (label_info_ptr != OPC_NIL)
			{		
			/* Pass the list to the user specified search function */
			/* This function will return an index of the selected  */
			/* nhlfe.											   */
			nhlfe_index = weighted_selection_function (label_info_ptr->nhlfe_lptr);
			
			/* If NHLFE does not exist then return NIL				*/
			if (nhlfe_index < 0)
				FRET (OPC_NIL);
			
			/* Obtain NHFLE from the index */
			nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, nhlfe_index);
			
			if (tt_instance_pptr != OPC_NIL)
				{
				/* Fill in the Traffic Trunk Instance Too					*/
				*tt_instance_pptr = label_info_ptr->traffic_trunk_instance_ptr;
				}
			}
		}
	
	FRET (nhlfe_ptr);
	}

MPLS_EXPORT MplsT_Label_Info*
mpls_binding_from_label_find (MplsT_Label_Space_Handle label_space_handle, 
	MplsT_Label label)
	{
	MplsT_Label_Info*		label_info_ptr = OPC_NIL; 
	
	FIN (mpls_binding_from_label_find (label_space_handle, label)); 
	
	/* Check for invalid label Space Handle */
	if (label_space_handle != OPC_NIL)
		{
		/* Lookup the label in ILM vector */
		label_info_ptr = (MplsT_Label_Info*) prg_vector_access (label_space_handle->ilm_table_ptr, label);
		}
	
	
	FRET (label_info_ptr); 
	}

MPLS_EXPORT MplsT_Label_Info*
mpls_binding_from_fec_find (MplsT_Label_Space_Handle label_space_handle,
								MplsT_FEC fec) 	
	{
	MplsT_Label_Info*		label_info_ptr = OPC_NIL;
	
	FIN (mpls_binding_from_fec_find (MplsT_Label_Space_Handle label_space_handle,
								MplsT_FEC fec));
 	
	/* Check for invalid label Space Handle */
	if (label_space_handle != OPC_NIL)
		{
		/* Lookup the FEC in FLM hash table */
		label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, fec);
		}
	
	FRET (label_info_ptr);
	}
	
	

MPLS_EXPORT MplsT_NHLFE*
mpls_nhlfe_from_label_find (MplsT_Label_Space_Handle label_space_handle,
								  MplsT_Label label)
	{
	MplsT_Label_Info*	label_info_ptr 	= OPC_NIL;
	MplsT_NHLFE*		nhlfe_ptr 		= OPC_NIL;
	int					nhlfe_index 	= OPC_INT_UNDEF;
	
	/** This function returns an index of the NHLFE which is chosen 	**/
	/** from the set of NHLFEs by a user specified function.			**/
	FIN (mpls_nhlfe_from_label_find (MplsT_Label_Space_Handle label_space_handle,
								  MplsT_label label));
	
	if (OPC_NIL == label_space_handle)
		{
		/* Print a Sim Log Message explaining reason for this Sim End 	*/
		mpls_invalid_label_space_log_write ();

		op_sim_end ("Fatal MPLS Error:",
					"No next hop information found in MPLS Table", 
					"Check Simulation Log Message for more details.",
					OPC_NIL);
		}
	
	/* Lookup the FEC in FLM hash table 								*/
	label_info_ptr = (MplsT_Label_Info*) prg_vector_access (label_space_handle->ilm_table_ptr, label);
	
	/* Check for the validity of the label 								*/
	if (label_info_ptr != OPC_NIL)
		{
		/* Pass the list to the user specified search function 			*/
		/* This function will return an index of the selected  			*/
		/* nhlfe.											   			*/
		nhlfe_index = simple_selection_function (label_info_ptr->nhlfe_lptr); 
		/* To enable statistical load balancing use weighted selection    */
		/* However, there could be some problem with the re-normalization */
		/* code. 														  */
		/* nhlfe_index = weighted_selection_function (label_info_ptr->nhlfe_lptr); */ 
		
		/* Obtain NHFLE from the index 									*/
		nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, nhlfe_index);
		}
	
	FRET (nhlfe_ptr);
	}

MPLS_EXPORT MplsT_NHLFE*
mpls_nhlfe_get_position_n 	(MplsT_Label_Space_Handle label_space_handle, int nhlfe_index)
	{
	MplsT_NHLFE* 	nhlfe_ptr = OPC_NIL;
	
	/** This function gets an nhlfe entry with index n from **/
	/** NHFLE table.										**/
	FIN (mpls_nhlfe_get_position_n 	(int nhlfe_index));
	
	nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, nhlfe_index);
	
	FRET (nhlfe_ptr);
	}
	
	
MPLS_EXPORT void
mpls_label_free (MplsT_Label_Space_Handle label_space_handle, MplsT_Label label_to_be_freed)
	{
	MplsT_Label_Info*	label_info_ptr_ilm = OPC_NIL;
	MplsT_Label_Info*	label_info_ptr_flm = OPC_NIL;
	MplsT_Label*		label_ptr = OPC_NIL;	
	
	/** This function makes the label available for reuse **/
	FIN (mpls_label_free (MplsT_Label_Space_Handle label_space_handle, MplsT_Label label_to_be_freed));
	
	/* Lookup label info structure in ILM */
	label_info_ptr_ilm = (MplsT_Label_Info*) prg_vector_access (label_space_handle->ilm_table_ptr, label_to_be_freed);
   		
	/* Check for the validity of the label */
	if (label_info_ptr_ilm != OPC_NIL)
		{
		/* Insert the label in the list of reusable labels */
		label_ptr = (MplsT_Label*) op_prg_mem_alloc (sizeof (MplsT_Label));
		*label_ptr = label_to_be_freed;
		*label_ptr = label_to_be_freed; 
		op_prg_list_insert (label_space_handle->freed_labels_lptr, label_ptr, OPC_LISTPOS_TAIL); 
		
		/* Free the list of NHLFE bindings*/
		op_prg_list_free (label_info_ptr_ilm->nhlfe_lptr);
		label_info_ptr_ilm->nhlfe_lptr = OPC_NIL; 
	
		/* Reset the binding between fec and label */
		if (label_info_ptr_ilm->fec != OPC_NIL)
			{
			label_info_ptr_flm = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr,
																				 label_info_ptr_ilm->fec);		
			/* Check for the validity of the label */
			if (label_info_ptr_flm != OPC_NIL)
				{
				label_info_ptr_flm->label = MplsC_Label_Not_Used;
				}
			}
		}
	
	FOUT;
	}



MPLS_EXPORT Boolean
mpls_fec_exists (MplsT_Label_Space_Handle label_space_handle,
								MplsT_FEC fec)
	{
	MplsT_Label_Info*	label_info_ptr = OPC_NIL;
	Boolean 			fec_exists = OPC_FALSE;
	
	FIN (mpls_fec_exists (MplsT_Label_Space_Handle label_space_handle,
								MplsT_FEC fec));
	
	/* Lookup the FEC in FLM hash table */
	label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, fec); 

	if (label_info_ptr != OPC_NIL)
		{
		fec_exists = OPC_TRUE;
		}
	
	FRET (fec_exists);
	}
						  


MPLS_EXPORT int	
simple_selection_function (List* nhlfe_list)
	{
	int					nhlfe_index 		= -1;
	MplsT_NHLFE_Info*	temp_nhlfe_entry 	= OPC_NIL;
	int					nhlfe_list_size;
	
	/** This is a simple selection function which always **/
	/** takes the first NHLFE from the list.			 **/
	FIN (simple_selection_function (List* nhlfe_list));
	
	if (nhlfe_list != OPC_NIL)
		{						
		nhlfe_list_size = op_prg_list_size (nhlfe_list);
				
		if (nhlfe_list_size > 0)
			{
			temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (nhlfe_list, OPC_LISTPOS_TAIL);
			
			nhlfe_index = temp_nhlfe_entry->nhlfe_index;			
			}
		}			
	FRET (nhlfe_index);
	}


MPLS_EXPORT int	
weighted_selection_function (List* nhlfe_list)
	{
	int					nhlfe_index 		= -1;
	MplsT_NHLFE_Info*	temp_nhlfe_entry 	= OPC_NIL;
	double				reqd_weight = 0.0;
	double				total_weight = 0.0;
	int					nhlfe_list_size;
	Boolean				nhlfe_found = OPC_FALSE;
	int					list_index 		= -1;
	
	/** This selection function picks the NHLFE from	**/
	/*  the list of NHLFEs based on their weights.		**/
	FIN (weighted_selection_function (List* nhlfe_list));
	
	if (nhlfe_list != OPC_NIL)
		{		
		nhlfe_list_size = op_prg_list_size (nhlfe_list);
				
		reqd_weight = op_dist_uniform (1.0);
   
		for (list_index = 0; list_index < nhlfe_list_size; list_index++)
			{
			temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (nhlfe_list, list_index);
			
			/* Get weight of NHLFE entry and increment total weight.	*/
			/* Unless the LSP which corresponds to this NHLFE is		*/
			/* a backup LSP. In this case, weight will be set to -1.	*/
			/* If an LSP fails, it's weight will be set to -2.			*/
			/* Convention : backup, operational = -1;					*/
			/* 				any,	non-operational = -2				*/			
			if (temp_nhlfe_entry->weight >= 0)
				{
				total_weight += temp_nhlfe_entry->weight;
		
				if (total_weight >= reqd_weight)
					{
					nhlfe_index = temp_nhlfe_entry->nhlfe_index;
					nhlfe_found = OPC_TRUE;										
					break;
					}
				}
			}
		
		/* We have not found a primary LSP so look for the first backup */
		/* LSP now.														*/
		if (nhlfe_found == OPC_FALSE)
			{
			for (list_index = 0; list_index < nhlfe_list_size; list_index++)
				{
				temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (nhlfe_list, list_index);			
								
				if (temp_nhlfe_entry->weight == Backup_LSP_Weight)
					{					
					nhlfe_index = temp_nhlfe_entry->nhlfe_index;										
					break;
					}
				}
			}
		}	
	FRET (nhlfe_index);
	}

MPLS_EXPORT Boolean
mpls_support_ingress_ler_check (Objid node_objid)
	{
	int						te_bindings_number;
	int						binding_index;
	Objid					mpls_params_comp_objid;
	Objid					mpls_params_row_objid;
	Objid					trunk_comp_objid;
	Objid					binding_row_objid;
	Objid					lsp_comp_objid;
	Objid					lsp_row_objid;
	Objid					primary_lsp_row_objid;
	Objid					primary_lsp_objid;
	int						lsp_index;
	char					lsp_name [256] = "";
	Boolean					ingress_ler_status = OPC_FALSE;
	int 					num_lsps;
	
	/* This function checks if there is any LSP originating from 	*/
	/* this node. It determines which of LSPs originate from this 	*/
	/* node	by looking at the MPLS attributes of the node.			*/
	
	FIN (mpls_support_ingress_ler_check ());

	/* Get objid of Traffic Trunk Profiles attribute */
	if (op_ima_obj_attr_exists (node_objid, "MPLS Parameters") == OPC_TRUE)
		{
		/* Get the Object ID of MPLS Parameters						*/	
		op_ima_obj_attr_get (node_objid, "MPLS Parameters", &mpls_params_comp_objid);
		mpls_params_row_objid = op_topo_child (mpls_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (mpls_params_row_objid, "Traffic Mapping Configuration", &trunk_comp_objid);
		
		/* Get the number of TE bindings */
		te_bindings_number = op_topo_child_count (trunk_comp_objid, OPC_OBJTYPE_GENERIC);
		
		/* Loop through each binding */
		for (binding_index = 0; binding_index < te_bindings_number; binding_index++)
			{
			binding_row_objid = op_topo_child (trunk_comp_objid, OPC_OBJTYPE_GENERIC, binding_index);
			
			/*	Get LSP compound object id */ 
			op_ima_obj_attr_get (binding_row_objid, "LSP", &lsp_comp_objid);
			
			/* Get main Comp Objid */
			lsp_row_objid = op_topo_child (lsp_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
			/* Get Primary LSP specifications */
			op_ima_obj_attr_get (lsp_row_objid, "Primary LSPs", &primary_lsp_objid);
			
			/* Get total Primary LSPs */
			num_lsps =  op_topo_child_count (primary_lsp_objid, OPC_OBJTYPE_GENERIC);
			
			/* Loop through primary LSPs and check their Names */
			for (lsp_index = 0; lsp_index < num_lsps; lsp_index++)
				{
				primary_lsp_row_objid = op_topo_child (primary_lsp_objid, OPC_OBJTYPE_GENERIC, lsp_index);
				
				/* Get LSP name */
				op_ima_obj_attr_get (primary_lsp_row_objid, "LSP Name", lsp_name);
				
				if ( (ingress_ler_status == OPC_FALSE) && (strcmp (lsp_name, "Click to Choose..")) )
					{
					
					/* This is an Ingress LER for atleast one LSP 			*/
					ingress_ler_status = OPC_TRUE;
					
					FRET (ingress_ler_status);
					}
				}
			}
		}
	FRET (ingress_ler_status);
	}

MPLS_EXPORT MplsT_NHLFE* mpls_support_nhlfe_alloc (void)
	{
	static Boolean				first_time = OPC_TRUE;
	static Pmohandle			nhlfe_pmh;

	FIN (mpls_support_nhlfe_alloc ());

	if (first_time)
		{
		nhlfe_pmh = op_prg_pmo_define ("MplsT_NHLFE", sizeof (MplsT_NHLFE), 32);
		first_time = OPC_FALSE;
		}

	FRET ((MplsT_NHLFE *) op_prg_pmo_alloc (nhlfe_pmh));
	}


MPLS_EXPORT MplsT_NHLFE* mpls_support_nhlfe_create (MplsT_Lsp_Type type, MplsT_Label out_label, int out_iface,
	MplsT_Label_Operation operation, double bw, Objid lsp_objid, const char* lsp_name)
	{
	MplsT_NHLFE*				nhlfe_ptr;
	
	FIN (mpls_support_nhlfe_create ());

	nhlfe_ptr = mpls_support_nhlfe_alloc ();

	nhlfe_ptr->lsp_type 						= type;
	nhlfe_ptr->ref_count 						= 0;
	nhlfe_ptr->label_operation 					= operation;		
	nhlfe_ptr->outgoing_label 					= out_label;
	nhlfe_ptr->outgoing_interface 				= out_iface;
	nhlfe_ptr->lsp_status 						= OPC_TRUE;
	nhlfe_ptr->bw 								= bw;
	nhlfe_ptr->lsp_objid 						= lsp_objid;
	nhlfe_ptr->bypass_tunnel_name 				= OPC_NIL;
	nhlfe_ptr->link_flow_stat_index 			= 0;

	strcpy (nhlfe_ptr->lsp_name, lsp_name);	

	if (lsp_objid != OPC_OBJID_INVALID)
		{
		/* Registering statistics for LSP if and only if the */
		/* LSP object ID is valid							 */
		nhlfe_ptr->lsp_traf_in_bits_stathandle  	= op_stat_obj_reg ("LSP.Traffic In (bits/sec)", 
																lsp_objid, OPC_STAT_INDEX_NONE);
		nhlfe_ptr->lsp_traf_in_pkts_stathandle 		= op_stat_obj_reg ("LSP.Traffic In (packets/sec)", 
																lsp_objid, OPC_STAT_INDEX_NONE);
		nhlfe_ptr->lsp_utilization_stathandle 		= op_stat_obj_reg ("LSP.Utilization", 
																lsp_objid, OPC_STAT_INDEX_NONE);
		nhlfe_ptr->lsp_traf_out_bits_stathandle 	= op_stat_obj_reg ("LSP.Traffic Out (bits/sec)", 
																lsp_objid, OPC_STAT_INDEX_NONE);	
		nhlfe_ptr->lsp_traf_out_pkts_stathandle 	= op_stat_obj_reg ("LSP.Traffic Out (packets/sec)", 
																lsp_objid, OPC_STAT_INDEX_NONE);	
		nhlfe_ptr->lsp_pkt_delay_stathandle 		= op_stat_obj_reg ("LSP.Delay (seconds)", 
																lsp_objid, OPC_STAT_INDEX_NONE);
		}

	FRET (nhlfe_ptr);
	}
		
/* Called by Ingress Router to build its Forwarding table. 			*/
MPLS_EXPORT void 
mpls_support_ftn_build (MplsT_Label_Space_Handle* label_spaces_table_ptr,int in_iface, 
								MplsT_TE_Binding* te_binding,
								MplsT_NHLFE* nhlfe_ptr, 
								List* ip_fecs_lptr,
								double lsp_weight, int num_interfaces, Boolean global_label_space)
	{
	
	MplsT_Fec_Info*								fec_ptr 					= OPC_NIL;
	MplsT_Fec_Info*								new_fec_ptr 				= OPC_NIL;
	MplsT_Label_Space_Handle					label_space_handle;	
	MplsT_Traffic_Trunk*						traffic_trunk_ptr 			= OPC_NIL; 
	MplsT_TT_Instance*							traffic_trunk_instance_ptr 	= OPC_NIL;
	Boolean										fec_exists;
	int											nhlfe_index, fec_index;
	int											number_of_fec_entries;
	MplsT_NHLFE* 								nhlfe_to_be_inserted_ptr	= OPC_NIL;
	int											label_space_index;
	
	/* Buids FTN on the ingress node */
	FIN( mpls_support_ftn_build ( label_spaces_table_ptr, 
											te_binding, nhlfe_ptr, 
											ip_fecs_lptr, lsp_weight, num_interfaces));
	
	/* If the node is configured to use global label space, then do so.	*/
	label_space_index = (global_label_space) ? 0 : in_iface;
	
	/* Create label space for this interface if necessary 						*/
	if (label_spaces_table_ptr [label_space_index] == OPC_NIL)
		label_spaces_table_ptr [label_space_index] = mpls_label_space_create ();		

	label_space_handle 			= label_spaces_table_ptr [label_space_index];
	
	/* Obtain a reference to this traffic trunk information from	*/
	/* the central database											*/
	traffic_trunk_ptr = (MplsT_Traffic_Trunk*) oms_data_def_entry_access ("MPLS Traffic Trunks", 
																						te_binding->binded_trunk_name);
	/* Check for fec validity */
	if (traffic_trunk_ptr == OPC_NIL)
		{
		/* Write out log message */
		mpls_invalid_binding_object_log_write (te_binding->binded_trunk_name, MplsC_Trunk);
		}
	else
		{
		/* Create an instance of this traffic trunk						*/
		traffic_trunk_instance_ptr = (MplsT_TT_Instance*) mpls_support_traffic_trunk_activate (traffic_trunk_ptr);
			
		/* Check if this NHLFE already exist */
		nhlfe_to_be_inserted_ptr = mpls_support_nhlfe_already_exists (label_spaces_table_ptr, nhlfe_ptr, num_interfaces, global_label_space);

		/* 1. Insert NHLFE inside label space */
		nhlfe_index = mpls_nhlfe_into_label_space_insert (label_space_handle, nhlfe_to_be_inserted_ptr);
	
		/* Get the number of rules in the composite fec specification */
		number_of_fec_entries = op_prg_list_size (te_binding->binded_fecs_lptr);
	
		/* Install each fec rule */
		for (fec_index = 0; fec_index < number_of_fec_entries; fec_index++)
			{		
			fec_ptr = (MplsT_Fec_Info*) op_prg_list_access (te_binding->binded_fecs_lptr, fec_index);
		
			/* Make a copy of the FEC description and insert it */
			/* into the list which will be used by ip_rte_v4    */
			/* process to match incoming packets to FECs.		*/
			new_fec_ptr = (MplsT_Fec_Info*) op_prg_mem_copy_create (fec_ptr, 
													sizeof (MplsT_Fec_Info));	
			

			/* Store the interface for which this FEC is being used.	*/
			/* The attributes tie up an interface with a FEC name. But	*/
			/* internally, a unique FEC name is computed using both the	*/
			/* user-defined FEC and the incoming interface.				*/
			new_fec_ptr->in_iface = in_iface; 
			
			/* The FEC name carries the incoming interface. Since this is being	*/
			/* set now, the FEC name must be computed afresh.					*/
			new_fec_ptr->fec_name =	mpls_fec_compute (new_fec_ptr->tos,
											new_fec_ptr->protocol, 
											new_fec_ptr->src_addr_range_ptr, 
											new_fec_ptr->dest_addr_range_ptr,
											new_fec_ptr->src_port, 
											new_fec_ptr->dest_port, 
											new_fec_ptr->in_iface);

			/* Insert FEC description into the list */
			op_prg_list_insert (ip_fecs_lptr, new_fec_ptr, OPC_LISTPOS_TAIL);
		
			/* Install FEC into FTN */
			/* Check if fec has already been specifed for this label space */
			/* If not, create a new fec entry in the FTN table 			   */
			fec_exists = mpls_fec_exists (label_space_handle, new_fec_ptr->fec_name);

			if (!fec_exists)
			   {								  
			   mpls_new_fec_allocate (label_space_handle, new_fec_ptr->fec_name);			  				
			   }
  	
			/* Create a binding between a FEC and LSP */										
			mpls_nhlfe_to_fec_bind (label_space_handle, new_fec_ptr->fec_name, nhlfe_index, lsp_weight);

			if (traffic_trunk_instance_ptr != OPC_NIL)
				{
				/* Bind the same Traffic Trunk to the FECs	*/
				mpls_fec_to_traffic_trunk_bind (label_space_handle, new_fec_ptr->fec_name, 
												traffic_trunk_instance_ptr);		
				}				
			}
		}
	
	FOUT;
	}


/* Called by Intermediate and egress routers to build						*/
/* their Forwarding table. 													*/
MPLS_EXPORT void 
mpls_support_ilm_build (IpT_Rte_Module_Data* ip_module_data_ptr,int in_iface, 
								int incoming_label, 
								MplsT_NHLFE* nhlfe_ptr, 
								List* advertised_fecs_lptr)
	{
	MplsT_Fec_Info*							fec_ptr 			= OPC_NIL;
	MplsT_Label_Space_Handle				label_space_handle;	
	int										nhlfe_index;
	MplsT_NHLFE* 							nhlfe_to_be_inserted_ptr	= OPC_NIL;
	int 									num_interfaces		= 0;
	
	/* This functions installs the nhlfe for LSP on this non Ingress node 	*/
	FIN( mpls_support_ilm_build ( label_space_table_ptr, in_iface, incoming_label,
															 nhlfe_ptr, num_interfaces));
	
	/* Get the number of interfaces on this node							*/
	num_interfaces = ip_rte_num_interfaces_get (ip_module_data_ptr);
	
	if (in_iface == OPC_INT_UNDEF)
		{
		/* in_iface will be undefined if the ILM is being made for a PLR	*/
		/* or Bypass Tunnel													*/
		in_iface = 0;
		}
		
	/* Get the handle to Label Space										*/
	label_space_handle = mpls_label_space_handle_get (ip_module_data_ptr, in_iface);
		
	/* Check if this NHLFE already exist 							*/
	nhlfe_to_be_inserted_ptr = mpls_support_nhlfe_already_exists (ip_module_data_ptr->mpls_info_ptr->lib_space_table_ptr, 
																			nhlfe_ptr, num_interfaces, 
																			ip_mpls_label_space_is_global (ip_module_data_ptr));
		
	/* 1. Insert NHLFE inside label space 							*/
	nhlfe_index = mpls_nhlfe_into_label_space_insert (label_space_handle, nhlfe_to_be_inserted_ptr);
	
	/* 2. Create a binding between a label and a NHLFE 				*/
	mpls_nhlfe_to_label_bind (label_space_handle, incoming_label, nhlfe_index);
   	
	/* Also install the fec on this node Although it's not going 	*/
	/* to be used for forwarding, it is important to know which		*/
	/* fecs are installed on this node for rerouting.				*/
	if ( (advertised_fecs_lptr != OPC_NIL) && (op_prg_list_size (advertised_fecs_lptr) > 0) )
		{
		fec_ptr = (MplsT_Fec_Info*) op_prg_list_access (advertised_fecs_lptr, 0);
		mpls_nhlfe_to_fec_bind (label_space_handle, fec_ptr->fec_name, nhlfe_index, 1);
		}
	
	FOUT;
	
	}

static MplsT_NHLFE*
mpls_support_nhlfe_exists_in_label_space (MplsT_Label_Space_Handle label_space_handle, MplsT_NHLFE* passed_nhlfe_ptr, Boolean* match_found_ptr)
	{
	int					vector_size, vector_index;
	MplsT_NHLFE*		temp_nhlfe_ptr;
	
	/* Check for existence of an NHLFE in a given label space.	*/
	FIN (mpls_support_nhlfe_exists_in_label_space ());

	if (label_space_handle != OPC_NIL)
		{
		if (label_space_handle->nhlfe_table_ptr != OPC_NIL)
			{
			/* Get the size of the NHLFE Vector 		*/
			vector_size = prg_vector_size (label_space_handle->nhlfe_table_ptr);
			}
		
		for(vector_index = 0; vector_index < vector_size; vector_index++)
			{
			/* Get the first NHLFE and campare it with the passed NHLFE */
			temp_nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, vector_index);
			
			/* RSVP and CR-LDP may use the same NHLFE object to bind to multiple FECs and IGP shortcuts.	*/
			/* In that case, the passed in NHLFE must not be freed.											*/
			if (passed_nhlfe_ptr == temp_nhlfe_ptr)
				{
				*match_found_ptr = OPC_TRUE;
				temp_nhlfe_ptr->ref_count++;
				FRET (temp_nhlfe_ptr);
				}

			/* if NHLFE has been freed already, go to next one */
			if (temp_nhlfe_ptr == OPC_NIL)
				continue;
			
			/* If there is a match then copy the pointer to existing NHLFE and return TRUE 		*/
			/* Compare addresses also - VPN egress PEs may will contain multiple NHLFEs with	*/
			/* NULL outgoing labels, no LSP name and same outgoing intf (to CE). But the next	*/
			/* hop IP address will be different for different dest addresses. For CE interface,	*/
			/* the next hop will be the local intf address, but for others, the next hop will	*/
			/* be the CE interface address.														*/		
			if ( (passed_nhlfe_ptr->outgoing_label == temp_nhlfe_ptr->outgoing_label) && 
				(passed_nhlfe_ptr->outgoing_interface == temp_nhlfe_ptr->outgoing_interface) &&
				( strcmp (passed_nhlfe_ptr->lsp_name, temp_nhlfe_ptr->lsp_name) == 0) &&
				(ip_address_equal (passed_nhlfe_ptr->next_hop_address, temp_nhlfe_ptr->next_hop_address))) 
				{
				/* We have found the NHLFE for this LSP */
				*match_found_ptr = OPC_TRUE;
				
				/* Free memory */
				op_prg_mem_free (passed_nhlfe_ptr);
				
				/* Increment the reference counter of this nhlfe */
				temp_nhlfe_ptr->ref_count++;
				
				FRET (temp_nhlfe_ptr);
				}
			}
		}
	FRET (passed_nhlfe_ptr);
	}


/* LDP to have one NHLFE for each LSP instead of having many for each interface */
MPLS_EXPORT MplsT_NHLFE*
mpls_support_nhlfe_already_exists (MplsT_Label_Space_Handle* label_spaces_table_ptr, MplsT_NHLFE* passed_nhlfe_ptr, 
																		int num_interfaces, Boolean global_label_space)
	{
	Boolean 					match_found 		= OPC_FALSE;
	int 						table_index			= 0;
	MplsT_NHLFE* 				match_nhlfe_ptr;
	
	FIN (mpls_support_nhlfe_already_exists (label_spaces_table_ptr, passed_nhlfe_ptr, num_interfaces));
	
	if (global_label_space == OPC_TRUE)
		{
		/* Label Space is global so use the ptr to label space independent	*/
		/* of the incoming interface										*/
		match_nhlfe_ptr = mpls_support_nhlfe_exists_in_label_space (label_spaces_table_ptr [0], passed_nhlfe_ptr, &match_found);
		}
		
	else
		{
		/* Go through all label spaces till a match is found.	*/
		
		for(table_index = 0; (match_found == OPC_FALSE) && ( table_index < num_interfaces); table_index++)
			{
			match_nhlfe_ptr = mpls_support_nhlfe_exists_in_label_space (label_spaces_table_ptr [table_index], passed_nhlfe_ptr, &match_found);
			}
		}
	
	FRET (match_nhlfe_ptr);
	}

MPLS_EXPORT void
mpls_primary_nhlfe_list_from_fec_find (MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec, 
											MplsT_TT_Instance** tt_instance_pptr, List* primary_nhlfe_info_lptr)
	{
	MplsT_Label_Info*		label_info_ptr 		= OPC_NIL;
	MplsT_NHLFE_Info*		temp_nhlfe_info_ptr = OPC_NIL;
	int						nhlfe_list_size = 0, list_index = 0;	
	
	/** This function returns list of nhlfe_info_ptrs of the NHLFEs **/
	/** for all the prmary LSPs										**/
	FIN (mpls_primary_nhlfe_list_from_fec_find ());
	
	/* Lookup the FEC in FLM hash table 							*/
	label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, fec);
		
	/* Check for the validity of the label 							*/
	if ((label_info_ptr == OPC_NIL) ||
		(label_info_ptr->nhlfe_lptr == OPC_NIL))
		FOUT;
	
	/* There exist nhlfes for this interface 						*/
	/* Get the number ofd NHLFEs in the list 						*/
	nhlfe_list_size = op_prg_list_size (label_info_ptr->nhlfe_lptr);
	
	/* Loop through all the NHLFEs and check there weights 			*/
	for (list_index = 0; list_index < nhlfe_list_size; list_index++)
		{
		/* Loop through all the NHLFEs and check there weights 		*/
		temp_nhlfe_info_ptr = (MplsT_NHLFE_Info*) op_prg_list_access (label_info_ptr->nhlfe_lptr, list_index);

		/* Get weight of NHLFE entry and check if its a Primary LSP	*/
		/* Unless the LSP which corresponds to this NHLFE is		*/
		/* a backup LSP. In this case, weight will be set to -1.	*/
		/* If an LSP fails, it's weight will be set to -2.			*/
		/* Convention : backup, operational = -1;					*/
		/* 				any,	non-operational = -2				*/			
		if (temp_nhlfe_info_ptr->weight > 0)
			{
			/* This is Primary LSP Insert this info into the list 	*/
			op_prg_list_insert (primary_nhlfe_info_lptr, temp_nhlfe_info_ptr, OPC_LISTPOS_TAIL);
			}
		}
	
	/* Fill in the Traffic Trunk Instance Too						*/
	*tt_instance_pptr = label_info_ptr->traffic_trunk_instance_ptr;
		
	FOUT;
	}

MPLS_EXPORT void
mpls_lib_support_end_lsp (MplsT_Label_Space_Handle* label_spaces_table_ptr, char* lsp_name, int num_interfaces)
	{
	int							vector_size			= 0;
	int 						table_index			= 0;
	int 						vector_index		= 0;
	MplsT_Label_Space_Handle 	label_space_handle	= OPC_NIL;
	MplsT_NHLFE* 				temp_nhlfe_ptr		= OPC_NIL;
	
	/** This function searches for the NHLFE for LSP that has ended, Removes NHLFE from the		**/
	/** Lib Space and frees the memory 															**/	
	FIN (mpls_lib_support_end_lsp (MplsT_Label_Space_Handle* lib_space_table_ptr, char* lsp_name, int num_interfaces));
	
	/* Lopop through all the interfaces and free the unwanted NHLFEs							*/
	for(table_index = 0; table_index < num_interfaces; table_index++)
		{
		/* Check if Label_space exist for this interface 										*/
		if (label_spaces_table_ptr [table_index] != OPC_NIL)
			{
			/* Get the Label Space handle														*/
			label_space_handle = label_spaces_table_ptr [table_index];
			
			if (label_space_handle->nhlfe_table_ptr != OPC_NIL)
				{
				/* Get the size of the NHLFE Vector 											*/
				vector_size = prg_vector_size (label_space_handle->nhlfe_table_ptr);
				}
			
			for(vector_index = 0; vector_index < vector_size; vector_index++)
				{
				/* Get the first NHLFE and check if this NHLFE is for LSP which ends now 		*/
				temp_nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, vector_index);
				
				/* Compare the passed NHLFE with existing NHLFE 								*/
				/* If there is a match then copy the pointer to existing NHLFE and return TRUE 	*/
				if ( strcmp (temp_nhlfe_ptr->lsp_name, lsp_name) == 0 )
					{
					/* This LSP has ended so remove the corresponding NHLFE from the Vector 	*/
					prg_vector_remove (label_space_handle->nhlfe_table_ptr, vector_index);
					
					/* Check if this NHLFE was bound to any FEC if so re-initialize the 		*/
					/* the FTN for those FECs													*/
					if (temp_nhlfe_ptr->fec_lptr != OPC_NIL)
						{
						mpls_lib_support_ftn_reinit (label_space_handle, temp_nhlfe_ptr, vector_index);
						}
					
					/* Adjust loop variables as the current element has been removed.			*/
					vector_index--;
					vector_size--;
					
					/* Check if nhlfe was freed then come out of the loop						*/
					/* If NHLFE was not freed then that means that there are other in 			*/
					/* TE Bindings using same NHLFE. Thus we should not free the NHLFE until	*/
					/* All TE Bindings accessing this NHLFE are removed.						*/
					if ( mpls_lib_support_nhlfe_free (temp_nhlfe_ptr) == OPC_COMPCODE_SUCCESS)
						FOUT;
					}
				}
			}
		}
	
	FOUT;
	}

MPLS_EXPORT Compcode
mpls_lib_support_nhlfe_free (MplsT_NHLFE* nhlfe_ptr)
	{
	
	/** This function check if the NHLFE for LSP is being refrenced by any other pointer		**/
	/** If no the free the memory for the NHLFE													**/
	FIN (mpls_lib_support_nhlfe_free (MplsT_NHLFE* nhlfe_ptr));
		
	/* Check if ref count is zero for thsi NHLFE */
	if (nhlfe_ptr->ref_count == 0)
		{
		/* Free the list of FECs and the list itself								*/
		while (op_prg_list_size (nhlfe_ptr->fec_lptr))
			{
			mpls_lib_support_fec_free ((MplsT_FEC) op_prg_list_remove (nhlfe_ptr->fec_lptr, OPC_LISTPOS_HEAD));
			}
		
		op_prg_mem_free (nhlfe_ptr->fec_lptr);
		
		/* Free the memory allocated to this NHLFE as the LSP has ended				*/
		op_prg_mem_free (nhlfe_ptr);
		
		nhlfe_ptr = OPC_NIL; 
		
		/* Return Success */
		FRET (OPC_COMPCODE_SUCCESS);
		}
	else
		{
		/* Decrement the Refrence Count */
		nhlfe_ptr->ref_count--;
		
		/* Return failure */
		FRET (OPC_COMPCODE_FAILURE);
		}
	}

MPLS_EXPORT void
mpls_lib_support_ftn_reinit (MplsT_Label_Space_Handle label_space_handle, MplsT_NHLFE* nhlfe_ptr, int vector_index)
	{
	int					index_i 			= 0;
	int					num_fecs 			= 0;
	MplsT_Label_Info*	label_info_ptr 		= OPC_NIL;
	MplsT_NHLFE_Info*	temp_nhlfe_entry 	= OPC_NIL;
	int					nhlfe_count			= 0;		
	int					total_size			= 0;
	MplsT_FEC			ith_fec 			= OPC_NIL;
	int					nhlfe_list_size		= 0;
	int					nhlfe_index			= 0;
	
	/* This procedure is usually called when the nhlfe that is passed in is about	*/
	/* to be deleted. The FTN that this nhlfe is a part of should be re-initialized */
	/* and the load balancing weights if any should be reset						*/
	FIN (mpls_lib_support_ftn_reinit (label_space_handle, nhlfe_ptr, vector_index));
	
	if (nhlfe_ptr->fec_lptr == OPC_NIL)
		FOUT;
	
	/* Loop through the FTNs that this NHLFE was part of							*/
	num_fecs = op_prg_list_size (nhlfe_ptr->fec_lptr);
	
	for (index_i = 0; index_i < num_fecs; index_i++)
		{
		ith_fec = (MplsT_FEC) op_prg_list_access (nhlfe_ptr->fec_lptr, index_i);
		
		
		/* Get the label information that contains information on 						*/
		label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, ith_fec);
	
		if (label_info_ptr == OPC_NIL)
			continue;
		
		/* Loop through all entries and find the combined size */
		/* Do not count backup LSPs.						   */
		nhlfe_list_size = op_prg_list_size (label_info_ptr->nhlfe_lptr);	
		for (nhlfe_index = (nhlfe_list_size - 1); nhlfe_index >= 0; nhlfe_index--)
			{
			temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (label_info_ptr->nhlfe_lptr, 
																		nhlfe_index);
			
			if (temp_nhlfe_entry->nhlfe_index == vector_index)
				{
				/* Remove this NHLFE from the list 									*/
				op_prg_list_remove (label_info_ptr->nhlfe_lptr, nhlfe_index);	
				}
			else if (temp_nhlfe_entry->weight >= 0)
				{
				/* We are keeping this nhlfe. Include it for the total weight			*/   
				total_size += temp_nhlfe_entry->original_weight; 
				
				/* Also reset the NHLFE entry's index into the vector				*/
				if (temp_nhlfe_entry->nhlfe_index > vector_index)
					temp_nhlfe_entry->nhlfe_index -= 1;
				}
			}
	
		/* recompute the nhlfe list size as NHLFE's might have been removed				*/
		nhlfe_list_size = op_prg_list_size (label_info_ptr->nhlfe_lptr);	
		
		/* Now normalize all weights by the total size */
		for (nhlfe_count = 0; nhlfe_count < nhlfe_list_size; nhlfe_count++)
			{
			temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (label_info_ptr->nhlfe_lptr, 
																		nhlfe_count);					
			
			if (temp_nhlfe_entry->weight >= 0)
				temp_nhlfe_entry->weight = temp_nhlfe_entry->original_weight/total_size; 
			}
		}
	
	FOUT;
	}
	
MPLS_EXPORT Boolean
mpls_lib_support_nhlfe_equal (MplsT_NHLFE* first_nhlfe_ptr, MplsT_NHLFE* second_nhlfe_ptr)
	{
	Boolean				nhlfe_match	= OPC_FALSE;
	
	/* This function compares if the two NHLFEs are equal						*/
	FIN (mpls_lib_support_nhlfe_equal (first_nhlfe_ptr, second_nhlfe_ptr));

	/* Check the validity of the NHLFEs											*/
	if ((first_nhlfe_ptr != OPC_NIL) && (second_nhlfe_ptr != OPC_NIL))
		{
		/* Compare the LSP names for each NHLFE									*/
		if (strcmp (first_nhlfe_ptr->lsp_name, second_nhlfe_ptr->lsp_name) == 0)
			{
			/* These NHLFEs are for same LSP so this is a match					*/
			nhlfe_match	= OPC_TRUE;	
			}
		}
	
	FRET(nhlfe_match);
	}


MPLS_EXPORT MplsT_FEC
mpls_lib_support_fec_copy_create (MplsT_FEC fec)
	{
	MplsT_FEC 				copy_fec = OPC_NIL;
	
	/* This function makes a copy of MPLS FEC name			*/
	FIN (mpls_lib_support_fec_copy_create (MplsT_FEC fec));
	
	/* Allocate the memory for copy_fec						*/
	copy_fec = (MplsT_FEC) op_prg_mem_alloc (strlen (fec) + 1);
   
	/* Copy the fec											*/
	strcpy (copy_fec, fec);
	
	FRET (copy_fec);
	}

MPLS_EXPORT void
mpls_lib_support_fec_free (MplsT_FEC fec)
	{
	/* This function frees the memory for passed FEC		*/
	FIN (mpls_lib_support_fec_free (MplsT_FEC fec));
	
	/* Free the memory for passed FEC						*/
	op_prg_mem_free (fec);
	
	FOUT;	
	}

MPLS_EXPORT void
mpls_lib_support_label_info_free (MplsT_Label_Info* label_info_ptr)
	{
	/* Function to de-allocate in depth a fec-label-nhlfes binding */
	/* At the end, it should also de-allocate the binding itself   */
	/* Attention: the label_info_ptr should have the list of nhlfe */
	/* de-allocated separately. This is done because NHLFEs list   */
	/* are shared between corresponding FLM and ILM bindings.      */
	FIN (mpls_lib_support_label_info_free (label_info)); 
	
	/* De-allocate fec; in label_free function, the fec    */
	/* has already been copied separately into the list    */
	/* of freed fecs for this label space. Also, fecs      */
	/* that are found in the fec lists inside NHLFEs       */
	/* copies of the original fecs from the label binding  */
	/* Last but not least, the fecs inside the FLM and ILM */
	/* binding are separate copies. 					   */
	mpls_lib_support_fec_free (label_info_ptr->fec); 
	
	/* De-allocate the traffic trunk, if any */
	if (label_info_ptr->traffic_trunk_instance_ptr != OPC_NIL)
		{
		op_prg_mem_free (label_info_ptr->traffic_trunk_instance_ptr); 
		}
	
	op_prg_mem_free (label_info_ptr); 
	
	FOUT; 
	}

MPLS_EXPORT void
mpls_lib_support_lsp_routes_export ()
	{
	static OmsT_Ext_File_Handle		ext_file_handle			= OPC_NIL;
	MplsT_Path_Info*				ith_path_info_ptr		= OPC_NIL;
	MplsT_Lsp_State_Info*			ith_lsp_state_ptr		= OPC_NIL;
	MplsT_Path_Attrs*				ith_path_attrs_ptr		= OPC_NIL;
	int								num_lsps				= 0;
	int								index_i					= 0;
	int 							num_routes 				= 0;
	int								route_index				= 0;
	List*							kth_route				= OPC_NIL;
	List*							lsp_lptr				= OPC_NIL;	
	
	/** This function exports the routes taken by the LSP	**/
	/** to an external GDF file in teh route browser format	**/
	/** This file is then read by the route browser for 	**/
	/** displaying the routes taken by the LSP's.			**/
	FIN (mpls_lib_support_lsp_routes_export (<args>));
	
	/* If we have already written to the file	*/
	/* then do not write again					*/
	if (ext_file_handle != OPC_NIL)
		FOUT;

	/* Make sure at least one dynamic LSP exists in the network	*/
	if (!Mpls_Path_Support_Lsp_Type_Exists (MplsC_Lsp_Type_Dynamic))
		FOUT;
	
	lsp_lptr = Mpls_Path_Support_Path_List_Get ();
	
	if (lsp_lptr != OPC_NIL)
		num_lsps = op_prg_list_size (lsp_lptr);
	
	if (num_lsps == 0)
		FOUT;
	
	/* Create a new file and get the handle to it	*/
	ext_file_handle = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME, "lsp_route_dump", OMSC_EXT_FILE_GDF);
	
	/* Write out path information for each LSP.	*/
	for (index_i = 0; index_i < num_lsps; index_i++)
		{
		/* Access info about this particular lsp */
		ith_path_info_ptr = (MplsT_Path_Info*) op_prg_list_access (lsp_lptr, index_i);
	
 		ith_path_attrs_ptr = (MplsT_Path_Attrs *) ith_path_info_ptr->path_attrs;
		
		if (MPLS_IS_STATIC_LSP (ith_path_attrs_ptr->lsp_type))
			continue;
		
		/* Get state information on this LSP based on its name			*/
		ith_lsp_state_ptr = (MplsT_Lsp_State_Info*) 
								Oms_Path_Support_Path_State_Get (OmsC_Path_Type_Mpls_Lsp,
																ith_path_info_ptr->name);
		
		if (ith_lsp_state_ptr->route_data_info_lptr == OPC_NIL)
			continue;
		
		num_routes = op_prg_list_size (ith_lsp_state_ptr->route_data_info_lptr);
		
		if (num_routes == 0) 
			continue;
			
		for (route_index = 0; route_index < num_routes; route_index++)
			{
			kth_route = (List *) op_prg_list_remove (ith_lsp_state_ptr->route_data_info_lptr, OPC_LISTPOS_HEAD);
			
			/* Since the route is being recorded by the pipeline stages	*/
			/* we must use the corresponding function for the export.	*/
			oms_rr_info_record_in_file_core (ext_file_handle, kth_route, OPC_NIL);
			
			/* The memory of the string is handled by OMS. The memory	*/
			/* of the list must be freed here.							*/	
			op_prg_mem_free (kth_route);			
			}
		
		op_prg_mem_free (ith_lsp_state_ptr->route_data_info_lptr);
		} /* End for each LSP	*/
	
	FOUT;
	}


MPLS_EXPORT void 
mpls_support_ilm_build_for_bypass_ingress (IpT_Rte_Module_Data* ip_module_data_ptr,	MplsT_NHLFE* nhlfe_ptr)
	{
	MplsT_Label_Space_Handle				label_space_handle;	
	int										space_index 				= OPC_INT_INVALID;
	void*									dummy_argument;	
	
	/* This functions installs the nhlfe for LSP on this non Ingress node */
	FIN(mpls_support_ilm_build_for_bypass_ingress ()); 
	
	/* Use Space index as 0 for Bypass Tunnels							*/
	space_index = 0;

	/* Get the handel to Label Space										*/
	label_space_handle = mpls_label_space_handle_get (ip_module_data_ptr, space_index);
		
	/* Set NHLFE parameters */
	/* We will reach here only for Bypass Tunnels. 	*/
	/* As in that case there are no FTNs because no	*/
	/* FECs or Traffic Trunks exist for Bypass		*/
	/* Tunnels										*/
	
	/* Insert NHLFE for this Bypass tunnel into bypass nhlfes		*/
	/* Hash Table hashed on the Bypass Tunnel name					*/
	
	/* 1. Check if the Hash table of Bypass NHLFEs exist			*/
	if (label_space_handle->bypass_tunnels_hash_table_ptr == OPC_NIL)
		{
		/* Create Bypass Tunnel Hash Table							*/
		label_space_handle->bypass_tunnels_hash_table_ptr = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, 1000);
		}
	
	/* Insert new fec entry in the hash table */
	prg_string_hash_table_item_insert (label_space_handle->bypass_tunnels_hash_table_ptr, nhlfe_ptr->lsp_name, nhlfe_ptr, &dummy_argument);
		
	/* Call the function to associate bypass tunnel with Primary LSP*/	
	mpls_associate_bypass_tunnel_nhlfe_with_primary_lsp (ip_module_data_ptr, nhlfe_ptr);

	FOUT;
	}

MPLS_EXPORT MplsT_Label_Space_Handle
mpls_label_space_handle_get (IpT_Rte_Module_Data* ip_module_data_ptr, int in_iface)
	{
	MplsT_Label_Space* 			label_space_ptr 		= OPC_NIL;
	int							space_index 			= OPC_INT_INVALID;
	MplsT_Label_Space_Handle*	label_spaces_table_ptr	= OPC_NIL;
	
	/** This function returns a Label Space handle depending		*/
	/* upon the label space allocation								*/
	FIN (mpls_label_space_handle_get (IpT_Rte_Module_Data* ip_module_data_ptr, int in_iface));

	/* If MPLS is not enabled on the node, return nil.	*/
	if (!ip_mpls_is_enabled (ip_module_data_ptr))
		FRET (OPC_NIL);
	
	/* Get the pointer to label map table on this node 				*/
	label_spaces_table_ptr = ip_module_data_ptr->mpls_info_ptr->lib_space_table_ptr;
	
	/* Check if the Label Space alloc is Global or Iface specific 	*/
	if (ip_mpls_label_space_is_global (ip_module_data_ptr) == OPC_TRUE)
		{
		/* Label Space is global so use the ptr to label space		*/
		/* independent of the incoming interface					*/
		space_index = 0;
		}
	else
		{
		/* Label Space is not global so use the ptr to label space	*/
		/* depending upon the incoming interface					*/
		space_index = in_iface;
		}
	
	/* Create label space for this interface if necessary 			*/
	if (label_spaces_table_ptr [space_index] == OPC_NIL)
		{
		/* Label space was not created earlier, thus create			*/
		/* one now													*/
		label_space_ptr 			= label_spaces_table_ptr [space_index] = mpls_label_space_create ();		
		}
	else
		{
		/* Label space already exist. Get the label space			*/
		label_space_ptr 			= label_spaces_table_ptr [space_index];
		}
		
	FRET (label_space_ptr);
	}


static void
mpls_associate_bypass_tunnel_nhlfe_with_primary_lsp (IpT_Rte_Module_Data* ip_module_data_ptr, MplsT_NHLFE* bt_nhlfe_ptr)
	{
	int							iface_index 			= 0;
	MplsT_Label_Space_Handle*	label_spaces_table_ptr	= OPC_NIL;
	int							num_ifaces 				= 0;
	int							nhlfe_index 			= 0;
	int							num_nhlfes 				= 0;
	MplsT_NHLFE* 				original_nhlfe_ptr		= OPC_NIL;
	
	/* This Function Associates the NHLFE of LSP being protected with	*/
	/* the NHLFE of Bypass Tunnel. The association is done at the time	*/
	/* when Bypass tunnel gets setup. We have already associated the	*/
	/* name of Bypass with the main LSP, thus when Bypass gets setup 	*/
	/* then look for all the LSPs that it is protecting and associate	*/
	/* its NHLFE with all the main LSPs									*/
	FIN (mpls_associate_bypass_tunnel_nhlfe_with_primary_lsp (IpT_Rte_Module_Data* ip_module_data_ptr, MplsT_NHLFE* bt_nhlfe_ptr));
	
	/* Get the pointer to label map table on this node 					*/
	label_spaces_table_ptr = ip_module_data_ptr->mpls_info_ptr->lib_space_table_ptr;
	
	/* Get the number of interfaces on the node 						*/
	num_ifaces = ip_rte_num_interfaces_get (ip_module_data_ptr);
	
	/* For all interfaces get the NHLFEs of the LSPs and check if 		*/
	/* they are being protected by this ypass Tunnel					*/
	for (iface_index = 0; iface_index < num_ifaces; iface_index ++)
		{
		/* check for validity of label space for this interface			*/
		if (label_spaces_table_ptr [iface_index] != OPC_NIL)
			{
			/* Check for validity of the NHLFE Table					*/
			if (label_spaces_table_ptr [iface_index]->nhlfe_table_ptr != OPC_NIL)
				{
				/* Get the number of NHLFEs on this interface			*/
				num_nhlfes = prg_vector_size (label_spaces_table_ptr [iface_index]->nhlfe_table_ptr);
		
				/* For each NHLFE check the name of the bypass Tunnel	*/	
				for (nhlfe_index = 0; nhlfe_index < num_nhlfes; nhlfe_index ++)
					{
					/* Obtain NHFLE from the index 						*/
					original_nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_spaces_table_ptr [iface_index]->nhlfe_table_ptr, nhlfe_index);
					
					if (original_nhlfe_ptr->bypass_tunnel_name != OPC_NIL)
						{
						/* Check if this LSp is being protected by this		*/
						/* Bypass Tunnel									*/
						if (strcmp (original_nhlfe_ptr->bypass_tunnel_name, bt_nhlfe_ptr->lsp_name) == 0)
							{
							/* Yes this LSP is being protected by this 		*/
							/* Bypass so associate BT NHLFE with main LSP 	*/
							original_nhlfe_ptr->bypass_nhlfe_ptr = bt_nhlfe_ptr;
							}
						}
					}
				}
			}
		}
	FOUT;
	}
		
MPLS_EXPORT void
mpls_support_notify_if_fast_reroute_with_ldp (Objid node_objid)
	{
	Objid					mpls_params_comp_objid;
	Objid					mpls_params_row_objid;
	char					fast_reroute_config [256];
	
	/* This function checks if there is Fast reroute	*/
	/* configured along with CR-LDP. If yes then log a	*/
	/* message for user to tell him that FRR will not	*/
	/* work with CR-LDP									*/
	
	FIN (mpls_support_notify_if_fast_reroute_with_ldp (Objid node_objid));

	/* Check if MPLS Parameters exist on this node					*/
	if (op_ima_obj_attr_exists (node_objid, "MPLS Parameters") == OPC_TRUE)
		{
		/* Get the object ID of the compound attribute MPLS Params	*/
		op_ima_obj_attr_get (node_objid, "MPLS Parameters", &mpls_params_comp_objid);
		
		/* Get the Objid of the first row of this object			*/
		mpls_params_row_objid = op_topo_child (mpls_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/* Get the value of the toggel attribute fast reroute status*/
		op_ima_obj_attr_get (mpls_params_row_objid, "Fast Reroute Status", &fast_reroute_config);
		
		/* Check for the user configuration for Fast Reroute Status */
		if (strcmp (fast_reroute_config, "Enabled") == 0)
			{
			/* FRR Status is enabled. Thus log a message to notify	*/
			/* that FRR will not work with CR-LDP					*/
			mpls_notify_fast_reroute_with_ldp ();
			}
		}
	FOUT
	}

MPLS_EXPORT void 
mpls_support_ilm_build_for_vpn_ingress (IpT_Rte_Module_Data* ip_module_data_ptr, MplsT_NHLFE* nhlfe_ptr)
	{
	MplsT_Label_Space_Handle				label_space_handle;	
	MplsT_NHLFE*							nhlfe_to_be_inserted_ptr;
	int										nhlfe_index;
	int										num_interfaces;
	
	/* This functions installs the nhlfe for VPN LSP on this Ingress PE node	*/
	FIN(mpls_support_ilm_build_for_vpn_ingress ( label_space_table_ptr, nhlfe_ptr));
	
	/* Get the number of interfaces on this node							*/
	num_interfaces = op_prg_list_size (ip_module_data_ptr->interface_table_ptr);
	
	/* Get the handel to Label Space											*/
	label_space_handle = mpls_label_space_handle_get (ip_module_data_ptr, MPLSC_VPN_LABEL_SPACE_INDEX);
		
	/* Check if this NHLFE already exist 									*/
	nhlfe_to_be_inserted_ptr = mpls_support_nhlfe_already_exists (ip_module_data_ptr->mpls_info_ptr->lib_space_table_ptr, 
																			nhlfe_ptr, num_interfaces, OPC_TRUE);
		
	/* 1. Insert NHLFE inside label space 									*/
	nhlfe_index = mpls_nhlfe_into_label_space_insert (label_space_handle, nhlfe_to_be_inserted_ptr);
	
	FOUT;
	}

MPLS_EXPORT void 
mpls_support_ilm_build_for_vpn_label (IpT_Rte_Module_Data* iprmd_ptr, MplsT_Label_Space_Handle label_space_handle, 	
	int incoming_label,  IpT_Address next_hop, int outgoing_intf)
	{
	int										nhlfe_index;
	MplsT_NHLFE* 							nhlfe_to_be_inserted_ptr	= OPC_NIL;
	int 									num_interfaces				= 0;
	MplsT_NHLFE*							nhlfe_ptr;
	
	/* This functions installs the nhlfe for LSP on this non Ingress node 	*/
	FIN (mpls_support_ilm_build_for_vpn_label ());
	
	/* Since this function is being called for egress PE, the label must 	*/
	/* be popped and there is no outgoing label.							*/
	nhlfe_ptr = mpls_support_nhlfe_create (MplsC_Lsp_Type_Dyn_Elsp, MPLSC_NULL_LABEL, outgoing_intf,
		Label_Operation_Pop, 
		0.0 /* bandwidth is not relevant */,
		OPC_OBJID_INVALID,
		"" /* No LSP name */);
	
	nhlfe_ptr->next_hop_address = ip_address_copy (next_hop);
	
	/* Check if this NHLFE already exist 									*/
	num_interfaces = ip_rte_num_interfaces_get (iprmd_ptr);
	nhlfe_to_be_inserted_ptr = mpls_support_nhlfe_already_exists (iprmd_ptr->mpls_info_ptr->lib_space_table_ptr, nhlfe_ptr, num_interfaces, OPC_TRUE); 
	
	/* 1. Insert NHLFE inside label space 									*/
	nhlfe_index = mpls_nhlfe_into_label_space_insert (label_space_handle, nhlfe_to_be_inserted_ptr);
	
	/* 2. Create a binding between a label and a NHLFE 						*/
	mpls_nhlfe_to_label_bind (label_space_handle, incoming_label, nhlfe_index);
   	
	FOUT;
	}


MPLS_EXPORT MplsT_NHLFE*
mpls_lib_support_nhlfe_from_dest_get (IpT_Address dest_loopback_addr, IpT_Rte_Module_Data* ip_module_data_ptr, int iface)
	{
	MplsT_NHLFE*					nhlfe_ptr 			= OPC_NIL;
	MplsT_Label_Space_Handle		label_space_handle;
	int								vector_size, vector_index;
	
	FIN (mpls_lib_support_nhlfe_from_dest_get (dest_loopback_addr));
	
	/* Check if Label_space exist for this interface */
	label_space_handle = mpls_label_space_handle_get (ip_module_data_ptr, iface);
	
	if (label_space_handle != OPC_NIL)
		{
		if (label_space_handle->nhlfe_table_ptr != OPC_NIL)
			{
			/* Get the size of the NHLFE Vector 		*/
			vector_size = prg_vector_size (label_space_handle->nhlfe_table_ptr);
			}
		
		for(vector_index = 0; vector_index < vector_size; vector_index++)
			{
			/* Get the first NHLFE and campare it with the passed NHLFE */
			nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_handle->nhlfe_table_ptr, vector_index);
			
			if (nhlfe_ptr != OPC_NIL)
				{
				/* Compare the passed NHLFE with existing NHLFE */
				/* If there is a match then copy the pointer to existing NHLFE and return TRUE */
				if (ip_address_equal (nhlfe_ptr->lsp_dest_address, dest_loopback_addr))
					{
					FRET (nhlfe_ptr);
					}
				}
			}
		}

	FRET (OPC_NIL);
	}

/* Called by Ingress Router to build its Forwarding table. 			*/
MPLS_EXPORT void 
mpls_support_ftn_for_igp_shortcut_build (IpT_Rte_Module_Data* iprmd_ptr, int in_iface, 
								MplsT_NHLFE* nhlfe_ptr, char* traversing_lsp_name,
								List* ip_fecs_lptr,
								double lsp_weight)
	{
	
	MplsT_Fec_Info*								fec_ptr;
	MplsT_Label_Space_Handle					label_space_handle;	
	Boolean										fec_exists;
	int											nhlfe_index;
	
	/* Buids FTN on the ingress node */
	FIN( mpls_support_ftn_for_igp_shortcut_build ());
	
	/* Retrieve handle to label space (global or interface-specific).	*/
	label_space_handle = mpls_label_space_handle_get (iprmd_ptr, in_iface);
	


	/* Allocate Memory for the FEC 									*/
	fec_ptr = (MplsT_Fec_Info*) op_prg_mem_alloc (sizeof (MplsT_Fec_Info));
		
	/* IGP shortcuts are chosen by route table lookups. They must not match	*/
	/* any FEC classification in ip_mpls_packet_classify. Their values must	*/
	/* be therefore set appropriately.										*/	
	fec_ptr->tos 	  	= No_Match_Int;
	fec_ptr->protocol 	= No_Match_Int;
	fec_ptr->src_port 	= No_Match_Int;
	fec_ptr->dest_port	= No_Match_Int;
	fec_ptr->in_iface 	= No_Match_Int; 

	fec_ptr->fec_name = prg_string_copy (traversing_lsp_name);
	
	/* Insert FEC description into the list */
	op_prg_list_insert (ip_fecs_lptr, fec_ptr, OPC_LISTPOS_TAIL);
	
	/* 1. Insert NHLFE inside label space 										*/
	nhlfe_index = mpls_nhlfe_into_label_space_insert (label_space_handle, nhlfe_ptr);
	
	/* Install FEC into FTN 													*/
	/* Check if fec has already been specifed for this label space 				*/
	/* If not, create a new fec entry in the FTN table 			   				*/
	fec_exists = mpls_fec_exists (label_space_handle, fec_ptr->fec_name);
	
	if (!fec_exists)
		{								  
		mpls_new_fec_allocate (label_space_handle, fec_ptr->fec_name);			  				
		}
	
	/* Create a binding between a FEC and LSP 									*/										
	mpls_nhlfe_to_fec_bind (label_space_handle, fec_ptr->fec_name, nhlfe_index, lsp_weight);
			
	FOUT;
	}

/* Called by Ingress Router to build its Forwarding table. 			*/
MPLS_EXPORT void 
mpls_support_ftn_for_non_binding_lsp_build (MplsT_Label_Space_Handle* label_spaces_table_ptr, int in_iface, int out_iface,
								int outgoing_label,	MplsT_NHLFE* nhlfe_ptr, char* traversing_lsp_name,
								Objid traversing_lsp_objid, double bandwidth)
	{
	MplsT_Label_Space_Handle					label_space_handle;	
	int											nhlfe_index;
		
	/* Buids FTN on the ingress node */
	FIN( mpls_support_ftn_for_non_binding_lsp_build ());
	
	/* Create label space for this interface if necessary 						*/
	if (label_spaces_table_ptr [in_iface] == OPC_NIL)
		{
		/* Label space was not created earlier, thus create						*/
		/* one now																*/
		label_space_handle 			= label_spaces_table_ptr [in_iface] = mpls_label_space_create ();		
		}
	else
		{
		/* Label space already exist. Get the label space						*/
		label_space_handle 			= label_spaces_table_ptr [in_iface];
		}
	
	/* Mark this as a dynamic LSP. Only E-LSP is supported currently */
	nhlfe_ptr->lsp_type 			= MplsC_Lsp_Type_Dyn_Elsp;

	/* Initialize nhlfe Reference Counter to 0 */
	nhlfe_ptr->ref_count			= 0;
	
	/* Set NHLFE parameters */
	/* If this is ingress node, set label operation to push */		
	nhlfe_ptr->label_operation 		= Label_Operation_Push;		
	nhlfe_ptr->outgoing_label 		= outgoing_label;
	nhlfe_ptr->outgoing_interface 	= out_iface;
	
	/* Store the information about bandwidth being stored for this LSP	 	 */ 
	nhlfe_ptr->bw 					= bandwidth;

	/* Store objid of the traversing lsp */
	nhlfe_ptr->lsp_objid 			= traversing_lsp_objid;
	strcpy (nhlfe_ptr->lsp_name, traversing_lsp_name);	
	
	/* Set the Status of this LSP to be active beyond this node		*/
	nhlfe_ptr->lsp_status = OPC_TRUE;
	
	/* Initialize flow stat index used for recording flow stats on the links */
	nhlfe_ptr->link_flow_stat_index = 0;

	/* 1. Insert NHLFE inside label space */
	nhlfe_index = mpls_nhlfe_into_label_space_insert (label_space_handle, nhlfe_ptr);
			
	FOUT;
	}

MPLS_EXPORT Boolean
mpls_nhlfe_for_fec_exist (MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec)
	{
	MplsT_Label_Info*		label_info_ptr 		= OPC_NIL;
	MplsT_NHLFE_Info*		temp_nhlfe_entry 	= OPC_NIL;
	int						nhlfe_list_size 	= 0;	
	int						list_index		 	= 0;	
	
	/** This function returns TRUE if a valid NHLFE exist for an FEC**/
	/** A valid NHLFE is any NHLFE with aweight -1 or higher.		**/
	/** This is because any 										**/
	/** 1. Operational Primary LSP will have positive weight		**/
	/** 2. Operational Backup LSP will have weight 	= -1			**/
	/** 3. Non-Operational LSP will have weight 	= -2			**/
	FIN (mpls_nhlfe_for_fec_exist (<args>));
	
	/* Check for the validity of Vector								*/
	if ((label_space_handle->nhlfe_table_ptr == OPC_NIL) || 
		(prg_vector_size (label_space_handle->nhlfe_table_ptr) <= 0))
		FRET (OPC_FALSE);
	
	/* Lookup the FEC in FLM hash table 							*/
	label_info_ptr = (MplsT_Label_Info*) prg_string_hash_table_item_get (label_space_handle->flm_table_ptr, fec);
	
	/* Check for the validity of the label 							*/
	if ((label_info_ptr == OPC_NIL) || (label_info_ptr->nhlfe_lptr == OPC_NIL))
		FRET (OPC_FALSE);
	
	/* Gget the NHLFE List size										*/
	nhlfe_list_size = op_prg_list_size (label_info_ptr->nhlfe_lptr);
	
	/* Loop through the list of NHLFEs and find a valid NHLFE		*/
	for (list_index = 0; list_index < nhlfe_list_size; list_index++)
		{
		/* Get the next NHLFE										*/
		temp_nhlfe_entry = (MplsT_NHLFE_Info*) op_prg_list_access (label_info_ptr->nhlfe_lptr, list_index);
		
		/* A valid NHLFE is any NHLFE with a weight -1 or higher.	*/
		/* This is because any 										*/
		/* 1. Operational Primary LSP will have positive weight		*/
		/* 2. Operational Backup LSP will have weight 	= -1		*/
		/* 3. Non-Operational LSP will have weight 		= -2		*/
		/* Backup_LSP_Weight = -1									*/
		if (temp_nhlfe_entry->weight >= Backup_LSP_Weight)
			FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
	}

MPLS_EXPORT void
mpls_lib_support_all_fecs_print (MplsT_Label_Space_Handle label_space_hndl)
	{
	List* flm_binding_lptr = OPC_NIL; 
	int	  num_flm_bindings; 
	int	  num_out_labels; 
	int	  i, j; 
	MplsT_Label_Info* label_info_ptr = OPC_NIL; 
	MplsT_NHLFE_Info* nhlfe_info_ptr = OPC_NIL; 
	MplsT_NHLFE*	  nhlfe_ptr = OPC_NIL; 

	/* This function prints all fecs and associated NHLFEs */
	/* that are installed in the given label space 		   */
	FIN (mpls_lib_support_all_fecs_print ()); 
	
	flm_binding_lptr = prg_string_hash_table_values_get (label_space_hndl->flm_table_ptr); 
	
	num_flm_bindings = op_prg_list_size (flm_binding_lptr); 
	
	for (i = 0; i < num_flm_bindings; i++)
		{
		label_info_ptr = (MplsT_Label_Info*) op_prg_list_remove (flm_binding_lptr, OPC_LISTPOS_HEAD); 
		
		/* For a FEC-local in-label binding,  	*/
		/* there could be several out-labels 	*/
		/* (as many as the number of next hops) */
		num_out_labels = op_prg_list_size (label_info_ptr->nhlfe_lptr); 
		if (label_info_ptr->fec != OPC_NIL)
			printf ("label info [%d]: fec(%s)", i, label_info_ptr->fec); 
		else
			printf ("label info [%d]: fec(NIL)", i); 
		
		for (j = 0; j < num_out_labels; j++)
			{
			nhlfe_info_ptr = (MplsT_NHLFE_Info*) op_prg_list_access (label_info_ptr->nhlfe_lptr, j); 
			nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_hndl->nhlfe_table_ptr, nhlfe_info_ptr->nhlfe_index);
			
			/* Alignment */
			if (j != 0)
				printf ("                              "); 
			
			printf ("--> label_in (%d), label_out (%d), intf_out (%d) \n", 
					label_info_ptr->label, nhlfe_ptr->outgoing_label, 
					nhlfe_ptr->outgoing_interface);
				
			}
		printf ("\n");
		}
	
	FOUT; 
	}

MPLS_EXPORT void
mpls_lib_support_nhlfes_print (MplsT_Label_Space_Handle label_space_hndl)
	{
	int					num_nhlfes; 
	int					i; 
	MplsT_NHLFE*		nhlfe_ptr; 				
	char				msg_str [256], dest_addr_str [256]; 
	
	FIN (mpls_lib_support_nhlfes_print (label_space_hndl)); 

	num_nhlfes = prg_vector_size (label_space_hndl->nhlfe_table_ptr); 
	sprintf (msg_str, "This label space contains %d NHLFEs:", num_nhlfes); 
	op_prg_odb_print_major (msg_str, OPC_NIL); 
	
	for (i = 0; i < num_nhlfes; i++)
		{
		nhlfe_ptr = (MplsT_NHLFE*) prg_vector_access (label_space_hndl->nhlfe_table_ptr, i); 
		
		if (OPC_NIL == nhlfe_ptr)
			{
			printf("%d. NHLFE NIL\n", i); 
			continue;
			}
		
		ip_address_print (msg_str, nhlfe_ptr->next_hop_address); 
		ip_address_print (dest_addr_str, nhlfe_ptr->lsp_dest_address);
		
		switch (nhlfe_ptr->label_operation)
			{
			case Label_Operation_Push:
				{
				printf ("%d.[NHLFE[%s]: label_op PUSH/next hop %s/outlabel %d]\n", 
					i, dest_addr_str, msg_str, nhlfe_ptr->outgoing_label); 
				break;
				}
				
			case Label_Operation_Pop:
				{
				printf ("%d.[NHLFE[%s]: label_op POP/next hop %s/outlabel %d]\n",
					i, dest_addr_str, msg_str,  nhlfe_ptr->outgoing_label); 
				break;
				}
				
			case Label_Operation_Swap:
				{
				printf ("%d.[NHLFE[%s]: label_op SWAP/next hop %s/outlabel %d]\n", 
					i, dest_addr_str, msg_str, nhlfe_ptr->outgoing_label); 
				break; 
				}
			default:
				{
				printf ("%d.[NHLFE[%s]: unrecognizable label_op/next hop %s/outlabel %d]\n", 
					i, dest_addr_str, msg_str,  nhlfe_ptr->outgoing_label); 
				break; 
				}
			}
				
		
		}

	FOUT; 
	}

MPLS_EXPORT void
mpls_lib_support_ilm_print (MplsT_Label_Space_Handle label_space_handle)
	{
	int	num_labels, i;
	FIN (mpls_lib_support_ilm_print ());

	num_labels = prg_vector_size (label_space_handle->ilm_table_ptr);
	
	printf ("Num labels: %d\n\n", num_labels);
	printf ("###\tLabel\t\tNum NHLFEs\n");
	printf ("---\t-----\t\t----------\n");

	for (i = 0; i < num_labels; i++)
		{
		MplsT_Label_Info* label_info_ptr;
		label_info_ptr = (MplsT_Label_Info *) prg_vector_access (label_space_handle->ilm_table_ptr, i);
		printf ("%d\t%d\t\t%d\n", i, label_info_ptr->label, op_prg_list_size (label_info_ptr->nhlfe_lptr));
		}

	FOUT;
	}
