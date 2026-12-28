/* The begsim code of the unset-attribute probe, as NLUAmk.em.c writes it into the INIT state of NLUA<n>P.
 * PROVENANCE: ours (2026-12-28).  NLUA_WHICH is 'o', 'n', 'a', 'b', 'p', 'q' or 'r', a #define the generator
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
	else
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
	printf ("NLUA DONE\n");
	}
fflush (stdout);
