/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/packet_analyzer/oms_pkt_analyzer.ex.c (27937 bytes, 698 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_pkt_analyzer.ex.c				*/
/* Opnet Model Support package			*/
/* Packet Analuzer Support sub-package	*/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.      */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Define symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */

#include	<oms_pkt_analyzer.h>
#include	<oms_protocol.h>
#include	<bridge_header.h>
#include	<string.h>
#include	<oms_tan.h>

/* ---- (SECTION_FUNC) Procedure Declarations ---- */

OMSC_EXPORT OmsT_Pkt_Analyzer_Info*
oms_pkt_analyzer_info_parse (Objid mod_objid, const char* attr_name)
	{
	Objid						pkt_analysis_comp_attr_objid;
	OmsT_Pkt_Analyzer_Info*		pkt_analyzer_info_ptr = OPC_NIL;
	int							i_th_spec;
	Objid						spec_entry_objid;
	Objid						filtering_info_objid;
	Objid						filtering_spec_objid;
	char						ip_address [50];
	char						filename [128];
	
	/** Parses information specified for the supplied attribute		**/
	/** and returns a data structure containing information on 		**/
	/** what needs to be analyzed. This contains information about	**/
	/** the time perioidss at which packets need to be analyzed,	**/
	/** and the filetering information used for analysis.			**/
	FIN (oms_pkt_analyzer_info_parse (mod_objid, attr_name));

	/* Allocate memory for storing packet sniffing specification.	*/
	pkt_analyzer_info_ptr = (OmsT_Pkt_Analyzer_Info *) op_prg_mem_alloc (sizeof (OmsT_Pkt_Analyzer_Info));
	
	/* Obtain the object identifier of the attribute used to		*/
	/* specify packet analysis informaiton.							*/
	op_ima_obj_attr_get (mod_objid, attr_name, &pkt_analysis_comp_attr_objid);

	/* Determine the number of rows specified for this attribute.	*/
	pkt_analyzer_info_ptr->num_specifications = op_topo_child_count (pkt_analysis_comp_attr_objid, OPC_OBJTYPE_GENERIC);

	/* Process further only if any captures have been specified.	*/
	if (pkt_analyzer_info_ptr->num_specifications > 0)
		{
		/* Allocate memory to store input specifications.			*/
		pkt_analyzer_info_ptr->analysis_rec_ptr = (OmsT_Pkt_Analyzer_Rec *)
			op_prg_mem_alloc (pkt_analyzer_info_ptr->num_specifications * sizeof (OmsT_Pkt_Analyzer_Rec));
			
		/* Loop through all the specifications and obtain input		*/
		/* specifications per row. Each row indicates a different	*/
		/* capture period.											*/
		for (i_th_spec = 0; i_th_spec < pkt_analyzer_info_ptr->num_specifications; i_th_spec++)
			{
			/* Obtain the object identifier for each entry (row)	*/
			/* in the specification table.							*/
			spec_entry_objid = op_topo_child (pkt_analysis_comp_attr_objid, OPC_OBJTYPE_GENERIC, i_th_spec);

			/* Determine the time at which packet capture starts.	*/
			op_ima_obj_attr_get (spec_entry_objid, "Start Time", &(pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].start_time));

			/* Determine the time at which packet capture ends.		*/
			op_ima_obj_attr_get (spec_entry_objid, "Stop Time", &(pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].stop_time));
			if (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].stop_time == -1.0)
				{
				pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].stop_time = OPC_DBL_INFINITY;
				}

			/* Retain the specified filtering information. This is	*/
			/* used to determine which packets need to be analysed.	*/
			op_ima_obj_attr_get (spec_entry_objid, "Filtering Information", &filtering_info_objid);
			filtering_spec_objid = op_topo_child (filtering_info_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get (filtering_spec_objid, "Protocol",
				&(pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].filtering_info.protocol));
			op_ima_obj_attr_get (filtering_spec_objid, "Source IP Address", ip_address);
			pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].filtering_info.source_ip_address = inet_address_create (ip_address, InetC_Addr_Family_v4);
			op_ima_obj_attr_get (filtering_spec_objid, "Destination IP Address", ip_address);
			pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].filtering_info.dest_ip_address = inet_address_create (ip_address, InetC_Addr_Family_v4);
			op_ima_obj_attr_get (filtering_spec_objid, "Source Port Number",
				&(pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].filtering_info.source_port));
			op_ima_obj_attr_get (filtering_spec_objid, "Destination Port Number",
				&(pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].filtering_info.destination_port));

			/* Determine the filename in which sniffed data needs	*/
			/* to be recorded.										*/
			op_ima_obj_attr_get (spec_entry_objid, "Capture Filename", filename);
			pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].file_map_ptr = oms_pkt_analyzer_file_open (filename, mod_objid);
		
			if (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].file_map_ptr == OPC_NIL)
				{
				/* Error has occured in the open file operation */
				/* discard this entry.							*/
				i_th_spec --;
				pkt_analyzer_info_ptr->num_specifications --;
				continue;
				}

			/* Set fields that are maintained by this package.		*/
			pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].file_map_ptr->frame_number = OPC_INT_INVALID;
			pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_spec].file_map_ptr->last_capture_time = OPC_DBL_INVALID;
			}
		}

	FRET (pkt_analyzer_info_ptr);
	}


OMSC_EXPORT OmsT_Pkt_Analysis_FileMap*
oms_pkt_analyzer_file_open (const char* file_name, Objid mod_objid)
	{
	static List*					filemap_listptr  = OPC_NIL;
	int								filemap_list_size;
	static char						model_name [256];
	static Boolean					model_name_already_read = OPC_FALSE;
	char							node_name [OMSC_HNAME_MAX_LEN];
	Boolean							dir_name_obtained;
	char							new_file_name [256];
	char							dir_name [256];
	int								i_th_entry;
	OmsT_Pkt_Analysis_FileMap*		i_th_filemap_entry;
	OmsT_Pkt_Analysis_FileMap*	    j_th_filemap_entry;

	/** Checks if a file is already open with the specified		**/
	/** filename. Retruns the same FILE* if it is already open	**/
	/** otherwise, create a new one. OPC_NIL is returned		**/
	/** if the file can not be opened for any reason.			**/
	FIN (oms_pkt_analyzer_file_open (filename, mod_objid));

	/* Create a list to main filename to file pointer mapping.	*/
	if (filemap_listptr == OPC_NIL)
		{
		filemap_listptr = op_prg_list_create ();
		}
	
	/* A new entry needs to be created.			*/
	i_th_filemap_entry = (OmsT_Pkt_Analysis_FileMap *) op_prg_mem_alloc (sizeof (OmsT_Pkt_Analysis_FileMap));
	
	/* Check if the filename is set as default.	*/
	if (strcmp (file_name, "default") == 0)
		{
		/* Obtain the model name for which the packet capture	*/
		/* needs to be performed.								*/
		if (model_name_already_read == OPC_FALSE)
			{
			/* Reset flag */
			model_name_already_read = OPC_TRUE;
			
			/* Read the attr */
			op_sim_info_get (OPC_STRING, OPC_SIM_INFO_OUTPUT_FILE_NAME, model_name);
			}

		/* Get the hierarchical name of the node */
		oms_tan_hname_get (op_topo_parent (mod_objid), node_name);
		oms_tan_dotted_hname_to_underscores (node_name);

		/* Create the file name to contain IP address information.	*/
		sprintf (new_file_name, "%s_%s-pkt_trace.csv", model_name, node_name);

		/* Obtain the primary model directory so that a file could	*/
		/* be opened there.											*/
		dir_name_obtained = oms_tan_primary_model_dir_name_get (dir_name);
		if (dir_name_obtained == OPC_TRUE)
			{
			/* Append the file to be opened to the directory where	*/
			/* it should be created.								*/
#if defined (HOST_PC_INTEL_WIN32)
			strcat (dir_name, "\\");
#else
			strcat (dir_name, "/");
#endif
			strcat (dir_name, new_file_name);

			/* Create the file name to be created along with the	*/
			/* directory path.										*/
			i_th_filemap_entry->file_name = (char *) op_prg_mem_alloc (strlen (dir_name) + 1);
			strcpy (i_th_filemap_entry->file_name, dir_name);
			}
		else
			{
			/* Unable to find primary model directory name. Create	*/
			/* the file name to be created in the directory from	*/
			/* where OPNET was started.								*/
			i_th_filemap_entry->file_name = (char *)op_prg_mem_alloc (strlen (new_file_name) + 1);
			strcpy (i_th_filemap_entry->file_name, new_file_name);
			}
		}
	else
		{
		/* The file name is not default							*/
		/* A specific file name has been provided. Obtain the	*/
		/* primary model directory so that a file could be		*/
		/* opened there.										*/
		dir_name_obtained = oms_tan_primary_model_dir_name_get (dir_name);
		
		if (dir_name_obtained == OPC_TRUE)
			{
			/* Append the file to be opened to the directory where	*/
			/* it should be created.								*/
#if defined (HOST_PC_INTEL_WIN32)
			strcat (dir_name, "\\");
#else
			strcat (dir_name, "/");
#endif
			strcat (dir_name, file_name);

			/* Create the file name to be created along with the	*/
			/* directory path.										*/
			i_th_filemap_entry->file_name = (char *) op_prg_mem_alloc (strlen (dir_name) + 1);
			strcpy (i_th_filemap_entry->file_name, dir_name);
			}
		else
			{
			/* Unable to find primary model directory name. Create	*/
			/* the file name to be created in the directory from	*/
			/* where OPNET was started.								*/
			i_th_filemap_entry->file_name = (char *)op_prg_mem_alloc (strlen (file_name) + 1);
			strcpy (i_th_filemap_entry->file_name, file_name);
			}
		}	

	/* Loop through the file list to determine if a file has	*/
	/* already been created for the specified filename.			*/
	filemap_list_size = op_prg_list_size (filemap_listptr);
	for (i_th_entry = 0; i_th_entry < filemap_list_size; i_th_entry++)
		{
		/* Access the i_th entry.	*/
		j_th_filemap_entry = (OmsT_Pkt_Analysis_FileMap *) op_prg_list_access (filemap_listptr, i_th_entry);

		if (strcmp (i_th_filemap_entry->file_name, j_th_filemap_entry->file_name) == 0)
			{
			/* Release memory allocated to the i_th_filemap_entry */
			op_prg_mem_free (i_th_filemap_entry->file_name);
			op_prg_mem_free (i_th_filemap_entry);

			/* An entry exists.		*/
			FRET (j_th_filemap_entry);
			}
		}

	/* Create the file to contain IP interface informaiton and	*/
	/* set a flag to restrict multiple file opens.				*/
	i_th_filemap_entry->file_ptr = fopen (i_th_filemap_entry->file_name, "w");
	
	if (i_th_filemap_entry->file_ptr == OPC_NIL)
		{
		/* Can not open file */
		op_prg_mem_free (i_th_filemap_entry->file_name);
		op_prg_mem_free (i_th_filemap_entry);
		FRET (OPC_NIL);
		}

	/* Insert the filemap into the static list */
	op_prg_list_insert (filemap_listptr, i_th_filemap_entry, OPC_LISTPOS_HEAD);

	/* Return the file pointer.	*/
	FRET (i_th_filemap_entry);
	}


OMSC_EXPORT void
oms_pkt_analyzer_info_capture (OmsT_Pkt_Analyzer_Info* pkt_analyzer_info_ptr, int protocol_type, Packet* pkptr)
	{
	/** Records information contained in the supplied packet.	**/
	FIN (oms_pkt_analyzer_info_capture (pkt_analyzer_info_ptr, protocol_type, pkptr));

	/* CHeck if this packet needs to be recorded. Packets with	*/
	/* a special flag (OMSC_PKT_ANALYZER_NOT_RECORD_FLAG) will	*/
	/* not be captured.											*/
	if (op_pk_encap_flag_is_set (pkptr, OMSC_PKT_ANALYZER_NOT_RECORD_FLAG) == OPC_FALSE)
		{
		/* Obtain the protocol type of the supplied packet.		*/
		switch (protocol_type)
			{
			case OMSC_PROTOCOL_TYPE_IP:
				/* This is an IP datagram.	*/
				oms_pkt_analyzer_ip_dgram_info_capture (pkt_analyzer_info_ptr, pkptr);
				break;

			case OMSC_PROTOCOL_TYPE_IPX:
				/* This is an IPX packet.	*/
				break;

			case StbC_Spanning_Tree_Protocol:
				/* This is a BPDU packet.	*/
				break;

			default:
				/* This is an unrecognized packet format.	*/
				break;
			}
		}

	/* Destroy the supplied packet.	*/
	op_pk_destroy (pkptr);

	FOUT;
	}


OMSC_EXPORT void
oms_pkt_analyzer_ip_dgram_info_capture (OmsT_Pkt_Analyzer_Info* pkt_analyzer_info_ptr, Packet* ip_dgram_pkptr)
	{
	IpT_Dgram_Fields*				ip_dgram_fields_ptr;
	char							src_node_str[OMSC_OBJNAME_MAX_LEN];
	char							dest_node_str[OMSC_OBJNAME_MAX_LEN];
	Packet*							transport_segptr, *frag_segptr;
	TcpT_Seg_Fields*				tcp_seg_fields_ptr;
	UdpT_Dgram_Fields*				udp_dgram_fields_ptr;
	int								i_th_file;
	Boolean							record_information = OPC_FALSE;
	double							delta_time;
	double							current_time;
	Boolean							flags_column_set = OPC_FALSE;
	static int						detailed_tcp_header_capture = -1;
	int								data_len = 0;
	List*							parent_pkt_lptr;
	
	/** Analyzes the supplied IP datagram. Currently only	**/
	/** TCP and UDP information is extracted and updated in	**/
	/** the specified file.									**/
	FIN (oms_pkt_analyzer_ip_dgram_info_capture (pkt_analyzer_info_ptr, ip_dgram_pkptr));

	/* Skip basetraf packets since they do not have higher layer data.	*/
	if (op_pk_encap_flag_is_set (ip_dgram_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) ||
		op_pk_encap_flag_is_set (ip_dgram_pkptr, OMSC_DEMAND_ENCAP_FLAG_INDEX) ||
		op_pk_encap_flag_is_set (ip_dgram_pkptr, OMSC_SECURITY_ENCAP_FLAG_INDEX))
		FOUT;
		
	/* Obtain the information contained in the IP datagram.	*/
	op_pk_nfd_access (ip_dgram_pkptr, "fields", &ip_dgram_fields_ptr);

	/* If this is a dest to source tracer packet, get out. Such packets do not 	*/
	/* have any encap field set.												*/
	if (ip_dgram_fields_ptr->protocol == IpC_Protocol_Basetraf)
		FOUT;

	/* Analysis of multicast traffic is not supported.	*/
	if (inet_address_is_multicast (ip_dgram_fields_ptr->dest_addr))
		FOUT;
	
	/* Broadcast packets are ignored by the packet analyzer					*/
	/* Since broadcast packets are defined only for IPv4, check first that	*/
	/* the processed packet is an IPv4 packet.								*/
	if ((inet_address_family_get (&(ip_dgram_fields_ptr->dest_addr))== InetC_Addr_Family_v4) &&
		(inet_address_is_broadcast (ip_dgram_fields_ptr->dest_addr,
		inet_default_smask_create (ip_dgram_fields_ptr->dest_addr)) == OPC_TRUE))
		{
		FOUT;
		}
	
	/* TCP header is available only in non-fragments and 	*/
	/* first fragments.										*/	
	if ((ip_dgram_fields_ptr->frag == 1) && ip_dgram_fields_ptr->offset != 0)
		{
		FOUT;
		}
	else
		{
		/* This is not a fragment, or it is the first fragment.	*/
		op_pk_nfd_get (ip_dgram_pkptr, "data", &transport_segptr);

		/* If it is the first fragment, get a copy of original	*/
		/* transport payload.									*/
		if (ip_dgram_fields_ptr->frag)
			{
			frag_segptr = transport_segptr;
			parent_pkt_lptr = op_sar_seg_parent_packets_access (frag_segptr);
			transport_segptr = (Packet *) op_prg_list_remove (parent_pkt_lptr, OPC_LISTPOS_HEAD);

			/* List is now empty since each fragment has only one parent in	*/
			/* IP. Multiple payloads are NOT concatenated.					*/
			op_prg_mem_free (parent_pkt_lptr);
			}
		}
	
	/* Currently only TCP packets are captured.	*/
	if (ip_dgram_fields_ptr->protocol == IpC_Protocol_Tcp)
		{
		/* Access the TCP header information.	*/
		op_pk_nfd_access (transport_segptr, "fields", &tcp_seg_fields_ptr);

		/* Check the mode in which to write out the TCP header information.	*/
		/* In 8.1.A, ACE file import does not use ACK, ECE, and CWR fields	*/
		/* To get these fields exported to the output *.csv file, you will	*/
		/* need to set the simulation attribute "Packet Analyzer Capture	*/
		/* Mode" to any positive integer other than "0".					*/
		if (detailed_tcp_header_capture == -1)
			{
			if (op_ima_sim_attr_exists ("Packet Analyzer Capture Mode") == OPC_TRUE)
				{
				op_ima_sim_attr_get (OPC_IMA_INTEGER, "Packet Analyzer Capture Mode", &detailed_tcp_header_capture);
				}
			else
				{
				detailed_tcp_header_capture = 0;
				}
			}
		
		/* Determine which files need to be updated with packet capture	*/
		/* information. This is based on how the filtering information	*/
		/* was specified for capturing packet traces.					*/
		for (i_th_file = 0; i_th_file < pkt_analyzer_info_ptr->num_specifications; i_th_file++)
			{
			/* Check if the filtering information specified by this		*/
			/* file matches the input packet contents.					*/
			record_information = oms_pkt_analyzer_update_information (pkt_analyzer_info_ptr, i_th_file,
				ip_dgram_fields_ptr->protocol,
				ip_dgram_fields_ptr->src_addr, ip_dgram_fields_ptr->dest_addr,
				tcp_seg_fields_ptr->src_port,  tcp_seg_fields_ptr->dest_port);

			if (record_information == OPC_TRUE)
				{
				/* Determine the current time.	*/
				current_time = op_sim_time ();
				
				/* Check if this is the first time this function is called.	*/
				if (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->frame_number == OPC_INT_INVALID)
					{
					/* This is the first packet data to be captured in this file.	*/

					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr,
						"\"Flags\",\"Frame\",\"Delta Time\",\"Destination\",\"Source\",\"Protocol\",\"Summary\"\n");

					/* Initialize elements to be used for recording data.	*/
					pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->last_capture_time = current_time;
					pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->frame_number = 1;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, "\"M\",");
					}
				else
					{
					pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->frame_number++;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, "\" \",");
					}

				/* Obtain the node name (hostname) for these IP addresses.	*/
				inet_address_to_nodename (ip_dgram_fields_ptr->src_addr, src_node_str);
				inet_address_to_nodename (ip_dgram_fields_ptr->dest_addr, dest_node_str);

				/* Compute the time since the last packet was captured.	*/
				delta_time = current_time - pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->last_capture_time;
				pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->last_capture_time = current_time;
 
				/* Record basic information in the specified file.		*/
				fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr,
					"%5d,%10f,\"[%s]\",\"[%s]\",\"TCP\",\"D=%d S=%d",
					pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->frame_number,
					delta_time, dest_node_str, src_node_str,
					tcp_seg_fields_ptr->dest_port, tcp_seg_fields_ptr->src_port);

				/* Record TCP flags-related information in the file.	*/
				if (detailed_tcp_header_capture != 0 &&
					tcp_seg_fields_ptr->flags & TCPC_FLAG_CWR)
					{
					flags_column_set = OPC_TRUE;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, " CWR ");
					}

				if (detailed_tcp_header_capture != 0 &&
					tcp_seg_fields_ptr->flags & TCPC_FLAG_ECE)
					{
					flags_column_set = OPC_TRUE;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, " ECE ");
					}

				if (tcp_seg_fields_ptr->flags & TCPC_FLAG_URG)
					{
					flags_column_set = OPC_TRUE;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, " URG ");
					}

				if (detailed_tcp_header_capture != 0 &&
					tcp_seg_fields_ptr->flags & TCPC_FLAG_ACK)
					{
					flags_column_set = OPC_TRUE;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, " ACK ");
					}

				if (tcp_seg_fields_ptr->flags & TCPC_FLAG_PSH)
					{
					flags_column_set = OPC_TRUE;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, " PSH ");
					}
	
				if (tcp_seg_fields_ptr->flags & TCPC_FLAG_RST)
					{
					flags_column_set = OPC_TRUE;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, " RST ");
					}

				if (tcp_seg_fields_ptr->flags & TCPC_FLAG_SYN)
					{
					flags_column_set = OPC_TRUE;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, " SYN ");
					}

				if (tcp_seg_fields_ptr->flags & TCPC_FLAG_FIN)
					{
					flags_column_set = OPC_TRUE;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, " FIN ");
					}

				/* If none of the flags are set, place a set of spaces	*/
				/* to provide proper indentation.						*/
				if(flags_column_set == OPC_FALSE)
					{
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, "     ");
					}

				/* For SYN & FIN packets, set the data_len to zero */
				if (tcp_seg_fields_ptr->flags & TCPC_FLAG_SYN || tcp_seg_fields_ptr->flags & TCPC_FLAG_FIN)
					data_len = 0;
				else
					data_len = tcp_seg_fields_ptr->data_len;
				
				/* Record standrad TCP segment header fields.	*/
				fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, "ACK=%d SEQ=%d LEN=%d WIN=%d\"\n",
					tcp_seg_fields_ptr->ack_num, tcp_seg_fields_ptr->seq_num, data_len, tcp_seg_fields_ptr->rcv_win);
				}
			}
		}

	else if (ip_dgram_fields_ptr->protocol == IpC_Protocol_Udp)
		{
		/* Access the UDP header information.	*/
		op_pk_nfd_access (transport_segptr, "fields", &udp_dgram_fields_ptr);
		
		/* Determine which files need to be updated with packet capture	*/
		/* information. This is based on how the filtering information	*/
		/* was specified for capturing packet traces.					*/
		for (i_th_file = 0; i_th_file < pkt_analyzer_info_ptr->num_specifications; i_th_file++)
			{
			/* Check if the filtering information specified by this		*/
			/* file matches the input packet contents.					*/
			record_information = oms_pkt_analyzer_update_information (pkt_analyzer_info_ptr, i_th_file,
				ip_dgram_fields_ptr->protocol,
				ip_dgram_fields_ptr->src_addr, ip_dgram_fields_ptr->dest_addr,
				udp_dgram_fields_ptr->src_port,  udp_dgram_fields_ptr->dest_port);

			if (record_information == OPC_TRUE)
				{
				/* Determine the current time.	*/
				current_time = op_sim_time ();
				
				/* Check if this is the first time this function is called.	*/
				if (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->last_capture_time == OPC_DBL_INVALID)
					{
					/* This is the first packet data to be captured in this file.	*/
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr,
						"\"Flags\",\"Frame\",\"Delta Time\",\"Destination\",\"Source\",\"Protocol\",\"Summary\"\n");

					/* Initialize elements to be used for recording data.	*/
					pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->last_capture_time = current_time;
					pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->frame_number = 1;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, "\"M\",");
					}
				else
					{
					pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->frame_number++;
					fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr, "\" \",");
					}

				/* Obtain the node name (hostname) for these IP addresses.	*/
				inet_address_to_nodename (ip_dgram_fields_ptr->src_addr, src_node_str);
				inet_address_to_nodename (ip_dgram_fields_ptr->dest_addr, dest_node_str);

				/* Compute the time since the last packet was captured.	*/
				delta_time = current_time - pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->last_capture_time;
				pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->last_capture_time = current_time;
				
				/* Record basic information in the specified file.		*/
				fprintf (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr,
					"%5d,%10f,\"[%s]\",\"[%s]\",\"UDP\",\"D=%d S=%d LEN=%d\"\n",
					pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->frame_number,
					delta_time, dest_node_str, src_node_str,
					udp_dgram_fields_ptr->dest_port, udp_dgram_fields_ptr->src_port, udp_dgram_fields_ptr->length - 8);
				}
			}
		}
	/* Destroy the transport packet as it is not needed anymore.	*/
	op_pk_destroy (transport_segptr);

	/* If this packet was a fragment, then that fragment needs to be destroyed as well.	*/
	if (ip_dgram_fields_ptr->frag)
		op_pk_destroy (frag_segptr);

	FOUT;
	}


OMSC_EXPORT Boolean
oms_pkt_analyzer_update_information (OmsT_Pkt_Analyzer_Info* pkt_analyzer_info_ptr, int file_index,
	int protocol, InetT_Address source_address, InetT_Address dest_address, int source_port, int dest_port)
	{
	Boolean				update_status     = OPC_FALSE;
	Boolean				protocol_match    = OPC_FALSE;
	Boolean				src_addr_match    = OPC_FALSE;
	Boolean				dest_addr_match   = OPC_FALSE;
	Boolean				source_port_match = OPC_FALSE;
	Boolean				dest_port_match   = OPC_FALSE;
	double				current_time;

	/** Checks if the files corresponding to the specified index	**/
	/** needs to update information contained in the packet which	**/
	/** supplied the passed-in arguments.							**/
	FIN (oms_pkt_analyzer_update_information (pkt_analyzer_info_ptr, file_index, protocol,
		source_address, dest_address, source_port, dest_port));

	/* Check if the current time is within this specification's		*/
	/* specified capture period.									*/
	current_time      = op_sim_time ();
	if (current_time > pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].start_time &&
		current_time <= pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].stop_time)
		{
		/* Check if the protocol is supported.	*/
		if (pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.protocol == -1 ||
			pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.protocol == protocol)
			{
			protocol_match = OPC_TRUE;
			}

		/* Check if the source addresses are the same.	*/
		if (inet_address_equal (pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.source_ip_address, source_address) ||
			(! inet_address_valid (pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.source_ip_address)))
			{
			src_addr_match = OPC_TRUE;
			}

		/* Check if the destination addresses are the same.	*/
		if (inet_address_equal (pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.dest_ip_address, dest_address) ||
			(! inet_address_valid (pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.dest_ip_address)))
			{
			dest_addr_match = OPC_TRUE;
			}
					
		/* Check if the source port is same.	*/
		if (pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.source_port == -1 ||
			pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.source_port == source_port)
			{
			source_port_match = OPC_TRUE;
			}

				/* Check if the protocol is supported.	*/
		if (pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.destination_port == -1 ||
			pkt_analyzer_info_ptr->analysis_rec_ptr [file_index].filtering_info.destination_port == dest_port)
			{
			dest_port_match = OPC_TRUE;
			}

		/* If all parameters are matched, then retrurn a success status indicating	*/
		/* that the file can be updated with the new packet information.			*/
		if (protocol_match == OPC_TRUE &&
			src_addr_match == OPC_TRUE && dest_addr_match == OPC_TRUE &&
			source_port_match == OPC_TRUE && dest_port_match == OPC_TRUE)
			{
			update_status = OPC_TRUE;
			}
		}

	FRET (update_status);
	}


OMSC_EXPORT void
oms_pkt_analyzer_file_close (OmsT_Pkt_Analyzer_Info* pkt_analyzer_info_ptr)
	{
	int					i_th_file;
	
	/** Closes all files open for this packet analysis data element	**/
	FIN (oms_pkt_analyzer_file_close (pkt_analyzer_info_ptr));

	/* If the packet analysis data element is OPC_NIL, there 	*/
	/* are no open files. Return immediately.					*/
	if (pkt_analyzer_info_ptr == OPC_NIL)
		{
		FOUT;
		}

	/* Loop though all the open files and close them.	*/
	for (i_th_file = 0; i_th_file < pkt_analyzer_info_ptr->num_specifications; i_th_file++)
		{
		fclose (pkt_analyzer_info_ptr->analysis_rec_ptr [i_th_file].file_map_ptr->file_ptr);
		}

	FOUT;
	}
