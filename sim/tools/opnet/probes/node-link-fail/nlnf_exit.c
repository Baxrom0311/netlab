/* Every interrupt after begsim: the exit executive of the IDLE state of NLNF<n>P.
 * PROVENANCE: ours (2026-12-28); the stream, statistic and remote lines are the K154 probe's that
 * stood in ../k154-node-fail-intrpts/ (ours, never run).  Rule 11 of the probe method: a guard
 * ends the run after 4000 invocations of any module. */
me = op_id_self ();
nd = op_topo_parent (me);
nlnf_name (me, myname);
nlnf_name (nd, ndname);
if (++nlnf_guard > 4000)
	{
	printf ("NLNF GUARD tripped\n");
	fflush (stdout);
	op_sim_end ("nlnf guard", "", "", "");
	}
itype = (int) op_intrpt_type ();
icode = (itype == OPC_INTRPT_SELF || itype == OPC_INTRPT_REMOTE) ? op_intrpt_code () : -1;
if (itype == OPC_INTRPT_STRM)
	{
	nlnf_say (ndname, myname, "STRM");
	pk = op_pk_get (op_intrpt_strm ());
	if (pk != OPC_NIL)
		{
		printf ("NLNF GOT node=%s module=%s t=%.17g created=%.17g bits=%.17g\n", ndname, myname,
			op_sim_time (), op_pk_creation_time_get (pk), (double) op_pk_total_size_get (pk));
		op_pk_destroy (pk);
		}
	}
else if (itype == OPC_INTRPT_STAT)
	{
	nlnf_say (ndname, myname, "STAT");
	printf ("NLNF LEVEL node=%s module=%s t=%.17g instat=%d level=%.17g\n", ndname, myname, op_sim_time (),
		op_intrpt_stat (), op_stat_local_read (op_intrpt_stat ()));
	if (strcmp (ndname, "s1") == 0 && strcmp (myname, "mac") == 0 && op_intrpt_stat () == 1)
		nlnf_timed (op_stat_local_read (1));
	}
else if (itype == OPC_INTRPT_FAIL)
	nlnf_say (ndname, myname, "FAILURE");
else if (itype == OPC_INTRPT_RECOVER)
	nlnf_say (ndname, myname, "RECOVERY");
else if (itype == OPC_INTRPT_SELF)
	{
	nlnf_say (ndname, myname, "SELF");
	if (strcmp (ndname, "s0") == 0)
		{
		/* the failed object: s1 in the 'k' and 'e' runs, the link in the 'l' and 'm' runs */
		peer = (NLNF_WHICH == 'l' || NLNF_WHICH == 'm') ? nlnf_link () : nlnf_node ("s1");
		if (icode > 100 && icode < 200) nlnf_write (peer, OPC_BOOLINT_DISABLED);
		if (icode > 200 && icode < 300) nlnf_write (peer, OPC_BOOLINT_ENABLED);
		if (icode >= 1000) nlnf_send (ndname, 2, icode - 1000);
		if (icode == 40)
			{
			printf ("NLNF FORCE s1.mac t=%.17g\n", op_sim_time ());
			op_intrpt_force_remote (400, nlnf_mac ("s1"));
			}
		if (icode == 501) { nlnf_write (nlnf_node ("s1"), OPC_BOOLINT_DISABLED); nlnf_write (nlnf_link (), OPC_BOOLINT_DISABLED); }
		if (icode == 502) nlnf_write (nlnf_link (), OPC_BOOLINT_DISABLED);
		if (icode == 503) nlnf_write (nlnf_node ("s0"), OPC_BOOLINT_ENABLED);
		if (icode == 504) nlnf_write (nlnf_node ("s1"), OPC_BOOLINT_DISABLED);
		if (icode == 505) { nlnf_write (nlnf_node ("s1"), OPC_BOOLINT_ENABLED); nlnf_write (nlnf_link (), OPC_BOOLINT_ENABLED); }
		if (icode == 506) nlnf_write (nlnf_link (), OPC_BOOLINT_ENABLED);
		}
	if (strcmp (ndname, "s1") == 0 && strcmp (myname, "mac") == 0 && (icode == 125 || icode == 250))
		nlnf_send (ndname, 2, icode);
	if (strcmp (ndname, "s1") == 0 && icode == 210)
		nlnf_queued (ndname, myname, me);
	}
else if (itype == OPC_INTRPT_REMOTE)
	{
	nlnf_say (ndname, myname, "REMOTE");
	if (strcmp (ndname, "s0") == 0 && icode == 60)
		nlnf_edges ();
	}
else
	nlnf_say (ndname, myname, "OTHER");
fflush (stdout);
