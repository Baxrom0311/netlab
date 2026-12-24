/* The begsim code of the K121/K2 probe, as NLAKmk.em.c writes it into the INIT state of NLAK<n>P.
 * PROVENANCE: ours (2026-12-24).  NLAK_WHICH is 's', 'i', 'k' or 'd', a #define the generator puts in the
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
	else if (NLAK_WHICH == 'i')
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
	else if (NLAK_WHICH == 'd')
		{
		iv = (int) op_ima_sim_attr_exists ("ATM Dynamic Routing Protocol");
		printf ("NLAK D1: simulation attribute ATM Dynamic Routing Protocol exists=%d\n", iv);
		fflush (stdout);
		iv = (int) ams_atm_DRP_sim_attr_get (OPC_FALSE);
		printf ("NLAK D2: ams_atm_DRP_sim_attr_get=%d (0 distance vector, 1 explicit PNNI, 2 fast-mode PNNI)\n", iv);
		fflush (stdout);
		}
	else
		{
		ici = op_ici_create ("ip_encap_req_v4");
		printf ("NLAK K0: ici_create ip_encap_req_v4 nil=%d\n", (int) (ici == OPC_NIL));
		fflush (stdout);
		iv = -7;
		rc = op_ici_attr_get (ici, "dest_addr", &iv);
		printf ("NLAK K1: unset integer, empty default, ip_encap_req_v4 dest_addr: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
		fflush (stdout);
		iv = -7;
		rc = op_ici_attr_get (ici, "multicast_major_port", &iv);
		printf ("NLAK K2: unset integer, empty default, ip_encap_req_v4 multicast_major_port: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
		fflush (stdout);
		iv = -7;
		rc = op_ici_attr_get (ici, "TTL", &iv);
		printf ("NLAK K3: unset integer, default 32: rc=%d value=%d\n", (int) rc, iv);
		fflush (stdout);
		op_ici_destroy (ici);
		ici = op_ici_create ("ip_encap_ind_v4");
		printf ("NLAK K4: ici_create ip_encap_ind_v4 nil=%d\n", (int) (ici == OPC_NIL));
		fflush (stdout);
		dv = -7.5;
		rc = op_ici_attr_get (ici, "iface_load", &dv);
		printf ("NLAK K5: unset double, empty default, ip_encap_ind_v4 iface_load: rc=%d untouched=%d value=%.17g\n", (int) rc, (int) (dv == -7.5), dv);
		fflush (stdout);
		rc = op_ici_attr_set (ici, "iface_speed", 1.5e6);
		dv = -7.5;
		rc2 = op_ici_attr_get (ici, "iface_speed", &dv);
		printf ("NLAK K6: double set then got: rc_set=%d rc_get=%d value=%.17g\n", (int) rc, (int) rc2, dv);
		fflush (stdout);
		iv = -7;
		rc = op_ici_attr_get (ici, "Type of Service", &iv);
		printf ("NLAK K7: unset integer, default 0: rc=%d value=%d\n", (int) rc, iv);
		fflush (stdout);
		op_ici_destroy (ici);
		ici = op_ici_create ("udp_command_inet");
		printf ("NLAK K8: ici_create udp_command_inet nil=%d\n", (int) (ici == OPC_NIL));
		fflush (stdout);
		p = (void *) &nlak_sentinel;
		rc = op_ici_attr_get (ici, "rem_addr", &p);
		printf ("NLAK K9: unset structure, empty default, udp_command_inet rem_addr: rc=%d untouched=%d nil=%d\n", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));
		fflush (stdout);
		p = (void *) &nlak_sentinel;
		rc = op_ici_attr_get (ici, "src_addr", &p);
		printf ("NLAK K10: unset structure, default OPC_NIL: rc=%d untouched=%d nil=%d\n", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));
		fflush (stdout);
		op_ici_destroy (ici);
		}
	printf ("NLAK DONE\n");
	}
fflush (stdout);
