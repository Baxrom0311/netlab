/* The begsim code of the K121/K2 probe, as NLAKmk.em.c writes it into the INIT state of NLAK<n>P.
 * PROVENANCE: ours (2026-12-24).  NLAK_WHICH is 's' or 'i', a #define the generator puts in the
 * header block; only processor `pa' runs it. */
myname[0] = '\0';
op_ima_obj_attr_get (op_id_self (), "name", myname);
if (strcmp (myname, "pa") == 0)
	{
	printf ("NLAK START which=%c success=%d failure=%d\n", NLAK_WHICH, (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);
	fflush (stdout);
	if (NLAK_WHICH == 's')
		{
		ici = op_ici_create ("ams_aal_handle");
		printf ("NLAK S0: ici_create ams_aal_handle nil=%d\n", (int) (ici == OPC_NIL));
		fflush (stdout);
		p = (void *) &nlak_sentinel;
		rc = op_ici_attr_get (ici, "sscop prohandle", &p);
		printf ("NLAK S1: unset structure, empty default: rc=%d untouched=%d nil=%d\n", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));
		fflush (stdout);
		rc = op_ici_attr_set (ici, "aal prohandle", (void *) &nlak_target);
		p = (void *) &nlak_sentinel;
		rc2 = op_ici_attr_get (ici, "aal prohandle", &p);
		printf ("NLAK S2: structure set then got: rc_set=%d rc_get=%d same=%d\n", (int) rc, (int) rc2, (int) (p == (void *) &nlak_target));
		fflush (stdout);
		iv = -7;
		rc = op_ici_attr_get (ici, "sscop connection exists", &iv);
		printf ("NLAK S3: unset integer, default 0: rc=%d value=%d\n", (int) rc, iv);
		fflush (stdout);
		op_ici_destroy (ici);
		}
	else
		{
		ici = op_ici_create ("atm_conn_ici");
		printf ("NLAK I0: ici_create atm_conn_ici nil=%d\n", (int) (ici == OPC_NIL));
		fflush (stdout);
		iv = -7;
		rc = op_ici_attr_get (ici, "primitive", &iv);
		printf ("NLAK I1: unset integer, default -1: rc=%d value=%d\n", (int) rc, iv);
		fflush (stdout);
		iv = -7;
		rc = op_ici_attr_get (ici, "payload type", &iv);
		printf ("NLAK I2: unset integer, empty default: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
		fflush (stdout);
		op_ici_destroy (ici);
		}
	printf ("NLAK DONE\n");
	}
fflush (stdout);
