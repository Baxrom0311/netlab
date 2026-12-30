/* The begsim code of the unset-attribute probe, as NLUAmk.em.c writes it into the INIT state of NLUA<n>P.
 * PROVENANCE: ours (2026-12-28).  NLUA_WHICH is one of "onabpqr" (2026-12-28) or "cdefghijklms" (2026-12-30), a #define the generator
 * puts in the header block; only processor `pa' runs it.  In every block the line that the kernel may
 * treat as fatal comes LAST, after its controls. */
myname[0] = '\0';
op_ima_obj_attr_get (op_id_self (), "name", myname);
if (strcmp (myname, "pa") == 0)
	{
	printf ("NLUA START which=%c success=%d failure=%d\n", NLUA_WHICH, (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);
	fflush (stdout);
	if (NLUA_WHICH == 'o')
		{
		iv = (int) op_ima_obj_attr_exists (op_id_self (), "priority");
		printf ("NLUA O1: object attribute priority exists=%d\n", iv);
		fflush (stdout);
		iv = (int) op_ima_obj_attr_exists (op_id_self (), "NLUA no such attribute");
		printf ("NLUA O2: object attribute that the object does not have exists=%d\n", iv);
		fflush (stdout);
		iv = -7;
		rc = op_ima_obj_attr_get (op_id_self (), "priority", &iv);
		printf ("NLUA O3: object attribute nobody assigned, priority: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
		fflush (stdout);
		}
	else if (NLUA_WHICH == 'n')
		{
		iv = -7;
		rc = op_ima_obj_attr_get (op_id_self (), "NLUA no such attribute", &iv);
		printf ("NLUA N1: get of an object attribute that the object does not have: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
		fflush (stdout);
		}
	else if (NLUA_WHICH == 'a')
		{
		iv = (int) op_ima_sim_attr_exists ("NLUA_absent");
		printf ("NLUA A1: simulation attribute nobody gave exists=%d\n", iv);
		fflush (stdout);
		iv = -7;
		rc = op_ima_sim_attr_get (OPC_IMA_INTEGER, "NLUA_absent", &iv);
		printf ("NLUA A2: get of a simulation attribute nobody gave: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
		fflush (stdout);
		}
	else if (NLUA_WHICH == 'b')
		{
		iv = (int) op_ima_sim_attr_exists ("NLUA_given");
		printf ("NLUA B1: simulation attribute given on the command line, declared by no model, exists=%d\n", iv);
		fflush (stdout);
		iv = -7;
		rc = op_ima_sim_attr_get (OPC_IMA_INTEGER, "NLUA_given", &iv);
		printf ("NLUA B2: get of it: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
		fflush (stdout);
		}
	else if (NLUA_WHICH == 'p')
		{
		pk = op_pk_create_fmt ("tcp_seg_v2");
		printf ("NLUA P0: pk_create_fmt tcp_seg_v2 nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "MSS Option");
			printf ("NLUA P1: unset integer field MSS Option is_set=%d\n", iv);
			fflush (stdout);
			rc = op_pk_nfd_set (pk, "Window Scaling Option", 3);
			iv = -7;
			rc2 = op_pk_nfd_get (pk, "Window Scaling Option", &iv);
			printf ("NLUA P2: integer field set then got: rc_set=%d rc_get=%d value=%d\n", (int) rc, (int) rc2, iv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "Window Scaling Option");
			printf ("NLUA P3: is_set after the set and the get=%d\n", iv);
			fflush (stdout);
			iv = -7;
			rc = op_pk_nfd_get (pk, "MSS Option", &iv);
			printf ("NLUA P4: get of the unset integer field: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "MSS Option");
			printf ("NLUA P5: is_set after that get=%d\n", iv);
			fflush (stdout);
			iv = -7;
			rc = op_pk_nfd_get (pk, "NLUA no such field", &iv);
			printf ("NLUA P6: get of a field the format does not have: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'q')
		{
		pk = op_pk_create_fmt ("gna");
		printf ("NLUA Q0: pk_create_fmt gna nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "command");
			printf ("NLUA Q1: integer field the format sets at creation, command, is_set=%d\n", iv);
			fflush (stdout);
			iv = -7;
			rc = op_pk_nfd_get (pk, "command", &iv);
			printf ("NLUA Q2: get of it: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		pk = op_pk_create_fmt ("bpdu_format");
		printf ("NLUA Q3: pk_create_fmt bpdu_format nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "root_path_cost");
			printf ("NLUA Q4: unset floating point field root_path_cost is_set=%d\n", iv);
			fflush (stdout);
			dv = -7.5;
			rc = op_pk_nfd_get (pk, "root_path_cost", &dv);
			printf ("NLUA Q5: get of the unset floating point field: rc=%d untouched=%d value=%.17g\n", (int) rc, (int) (dv == -7.5), dv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "root_path_cost");
			printf ("NLUA Q6: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'r')
		{
		pk = op_pk_create_fmt ("tcp_seg_v2");
		printf ("NLUA R0: pk_create_fmt tcp_seg_v2 nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "fields");
			printf ("NLUA R1: unset structure field fields is_set=%d\n", iv);
			fflush (stdout);
			p = (void *) &nlua_sentinel;
			rc = op_pk_nfd_get (pk, "fields", &p);
			printf ("NLUA R2: get of the unset structure field: rc=%d untouched=%d nil=%d\n", (int) rc, (int) (p == (void *) &nlua_sentinel), (int) (p == OPC_NIL));
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "fields");
			printf ("NLUA R3: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'c')
		{
		pk = op_pk_create_fmt ("tcp_seg_v2");
		printf ("NLUA C0: pk_create_fmt tcp_seg_v2 nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			idx = op_pk_nfd_name_to_index (pk, "Window Scaling Option");
			rc = op_pk_fd_set_int32 (pk, idx, 3, OPC_FIELD_SIZE_UNCHANGED);
			iv = -7;
			rc2 = op_pk_fd_get (pk, idx, &iv);
			printf ("NLUA C1: set then got by index, op_pk_fd_get: index_found=%d rc_set=%d rc_get=%d value=%d\n", (int) (idx >= 0), (int) rc, (int) rc2, iv);
			fflush (stdout);
			idx = op_pk_nfd_name_to_index (pk, "MSS Option");
			iv = (int) op_pk_fd_is_set (pk, idx);
			printf ("NLUA C2: unset integer field MSS Option by index: index_found=%d is_set=%d\n", (int) (idx >= 0), iv);
			fflush (stdout);
			iv = -7;
			rc = op_pk_fd_get (pk, idx, &iv);
			printf ("NLUA C3: op_pk_fd_get of the unset integer field by index: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			iv = (int) op_pk_fd_is_set (pk, idx);
			printf ("NLUA C4: is_set by index after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'd')
		{
		pk = op_pk_create_fmt ("tcp_seg_v2");
		printf ("NLUA D0: pk_create_fmt tcp_seg_v2 nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			idx = op_pk_nfd_name_to_index (pk, "Window Scaling Option");
			rc = op_pk_fd_set_int32 (pk, idx, 3, OPC_FIELD_SIZE_UNCHANGED);
			iv = -7;
			rc2 = op_pk_fd_get_int32 (pk, idx, &iv);
			printf ("NLUA D1: set then got by index, op_pk_fd_get_int32: index_found=%d rc_set=%d rc_get=%d value=%d\n", (int) (idx >= 0), (int) rc, (int) rc2, iv);
			fflush (stdout);
			idx = op_pk_nfd_name_to_index (pk, "MSS Option");
			iv = (int) op_pk_fd_is_set (pk, idx);
			printf ("NLUA D2: unset integer field MSS Option by index: index_found=%d is_set=%d\n", (int) (idx >= 0), iv);
			fflush (stdout);
			iv = -7;
			rc = op_pk_fd_get_int32 (pk, idx, &iv);
			printf ("NLUA D3: op_pk_fd_get_int32 of the unset integer field by index: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			iv = (int) op_pk_fd_is_set (pk, idx);
			printf ("NLUA D4: is_set by index after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'e')
		{
		pk = op_pk_create_fmt ("bpdu_format");
		printf ("NLUA E0: pk_create_fmt bpdu_format nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			idx = op_pk_nfd_name_to_index (pk, "root_path_cost");
			iv = (int) op_pk_fd_is_set (pk, idx);
			printf ("NLUA E1: unset floating point field root_path_cost by index: index_found=%d is_set=%d\n", (int) (idx >= 0), iv);
			fflush (stdout);
			dv = -7.5;
			rc = op_pk_fd_get_dbl (pk, idx, &dv);
			printf ("NLUA E2: op_pk_fd_get_dbl of the unset floating point field by index: rc=%d untouched=%d value=%.17g\n", (int) rc, (int) (dv == -7.5), dv);
			fflush (stdout);
			iv = (int) op_pk_fd_is_set (pk, idx);
			printf ("NLUA E3: is_set by index after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'f')
		{
		pk = op_pk_create_fmt ("tcp_seg_v2");
		printf ("NLUA F0: pk_create_fmt tcp_seg_v2 nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = -7;
			rc = op_pk_nfd_get_int32 (pk, "MSS Option", &iv);
			printf ("NLUA F1: op_pk_nfd_get_int32 of the unset integer field: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "MSS Option");
			printf ("NLUA F2: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'g')
		{
		pk = op_pk_create_fmt ("bpdu_format");
		printf ("NLUA G0: pk_create_fmt bpdu_format nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			dv = -7.5;
			rc = op_pk_nfd_get_dbl (pk, "root_path_cost", &dv);
			printf ("NLUA G1: op_pk_nfd_get_dbl of the unset floating point field: rc=%d untouched=%d value=%.17g\n", (int) rc, (int) (dv == -7.5), dv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "root_path_cost");
			printf ("NLUA G2: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'h')
		{
		pk = op_pk_create_fmt ("bpdu_format");
		printf ("NLUA H0: pk_create_fmt bpdu_format nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "root_id");
			printf ("NLUA H1: unset 64-bit integer field root_id is_set=%d\n", iv);
			fflush (stdout);
			lv = -7;
			rc = op_pk_nfd_get_int64 (pk, "root_id", &lv);
			printf ("NLUA H2: op_pk_nfd_get_int64 of the unset 64-bit integer field: rc=%d untouched=%d value=%.0f\n", (int) rc, (int) (lv == -7), (double) lv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "root_id");
			printf ("NLUA H3: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'i')
		{
		pk = op_pk_create_fmt ("tcp_seg_v2");
		printf ("NLUA I0: pk_create_fmt tcp_seg_v2 nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = -7;
			rc = op_pk_nfd_access (pk, "MSS Option", &iv);
			printf ("NLUA I1: op_pk_nfd_access of the unset integer field: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "MSS Option");
			printf ("NLUA I2: is_set after that access=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'j')
		{
		pk = op_pk_create_fmt ("bpdu_format");
		printf ("NLUA J0: pk_create_fmt bpdu_format nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "version1_length");
			printf ("NLUA J1: unset information field version1_length is_set=%d\n", iv);
			fflush (stdout);
			lv = -7;
			rc = op_pk_nfd_get (pk, "version1_length", &lv);
			printf ("NLUA J2: get of the unset information field, into 8 bytes: rc=%d untouched=%d value=%.0f\n", (int) rc, (int) (lv == -7), (double) lv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "version1_length");
			printf ("NLUA J3: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'k')
		{
		pk = op_pk_create_fmt ("ethernet_v2");
		printf ("NLUA K0: pk_create_fmt ethernet_v2 nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "preamble");
			printf ("NLUA K1: information field the format sets at creation, preamble, is_set=%d\n", iv);
			fflush (stdout);
			lv = -7;
			rc = op_pk_nfd_get (pk, "preamble", &lv);
			printf ("NLUA K2: get of the set information field, into 8 bytes: rc=%d untouched=%d value=%.0f\n", (int) rc, (int) (lv == -7), (double) lv);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "preamble");
			printf ("NLUA K3: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'l')
		{
		pk = op_pk_create_fmt ("gna");
		printf ("NLUA L0: pk_create_fmt gna nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "http pkt id");
			printf ("NLUA L1: unset packet id field http pkt id is_set=%d\n", iv);
			fflush (stdout);
			pkid = 77;
			rc = op_pk_nfd_get_pkid (pk, "http pkt id", &pkid);
			printf ("NLUA L2: op_pk_nfd_get_pkid of the unset packet id field: rc=%d untouched=%d value=%.0f\n", (int) rc, (int) (pkid == 77), (double) pkid);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "http pkt id");
			printf ("NLUA L3: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 'm')
		{
		pk = op_pk_create_fmt ("h225_ras_pkt");
		printf ("NLUA M0: pk_create_fmt h225_ras_pkt nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "Call Source");
			printf ("NLUA M1: unset object id field Call Source is_set=%d\n", iv);
			fflush (stdout);
			oid = (Objid) -7;
			rc = op_pk_nfd_get_objid (pk, "Call Source", &oid);
			printf ("NLUA M2: op_pk_nfd_get_objid of the unset object id field: rc=%d untouched=%d value=%d\n", (int) rc, (int) (oid == (Objid) -7), (int) oid);
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "Call Source");
			printf ("NLUA M3: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	else if (NLUA_WHICH == 's')
		{
		pk = op_pk_create_fmt ("udp_dgram_v2");
		printf ("NLUA S0: pk_create_fmt udp_dgram_v2 nil=%d\n", (int) (pk == OPC_NIL));
		fflush (stdout);
		if (pk != OPC_NIL)
			{
			iv = (int) op_pk_nfd_is_set (pk, "data");
			printf ("NLUA S1: unset packet field data is_set=%d\n", iv);
			fflush (stdout);
			pk2 = (Packet *) &nlua_sentinel;
			rc = op_pk_nfd_get_pkt (pk, "data", &pk2);
			printf ("NLUA S2: op_pk_nfd_get_pkt of the unset packet field: rc=%d untouched=%d nil=%d\n", (int) rc,
				(int) (pk2 == (Packet *) &nlua_sentinel), (int) (pk2 == OPC_NIL));
			fflush (stdout);
			iv = (int) op_pk_nfd_is_set (pk, "data");
			printf ("NLUA S3: is_set after that get=%d\n", iv);
			fflush (stdout);
			op_pk_destroy (pk);
			}
		}
	printf ("NLUA DONE\n");
	}
fflush (stdout);
