/* The begsim code of the node and link failure probe: the INIT state of NLNF<n>P, run by every
 * module of both nodes.  PROVENANCE: ours (2026-12-28); the 'k' schedule is the K154 probe's that
 * stood in ../k154-node-fail-intrpts/ (ours, never run).  Only s0.mac schedules failures.  The 'd'
 * and 'r' letters (2026-12-31, the K154 follow-up) reuse k's schedule on a node disabled from the
 * start. */
me = op_id_self ();
nd = op_topo_parent (me);
nlnf_name (me, myname);
nlnf_name (nd, ndname);
nlnf_say (ndname, myname, "INIT");
if (strcmp (ndname, "s0") == 0 && strcmp (myname, "mac") == 0)
	{
	printf ("NLNF START which=%c\n", NLNF_WHICH);
	nlnf_measure (nd);
	if (NLNF_WHICH == 'k' || NLNF_WHICH == 'd' || NLNF_WHICH == 'r')
		{
		/* k: s1 disabled at 1 s and enabled at 2 s, Node Only (oms_failrec_support.ex.c:549).
		 * d and r: s1 disabled from the start by its `condition' attribute in the network, with
		 * no failure event; r enables it at 2 s, d never does.  Everything else is k's. */
		if (NLNF_WHICH != 'k')
			printf ("NLNF S1COND t=%.17g cond=%d link=%d\n", op_sim_time (), nlnf_cond (nlnf_node ("s1")),
				nlnf_cond (nlnf_link ()));
		if (NLNF_WHICH == 'k')
			op_intrpt_schedule_self (1.0, 101);
		if (NLNF_WHICH != 'd')
			op_intrpt_schedule_self (2.0, 201);
		/* frames to s1 over the link: before, during, after */
		nlnf_at (0, 0.5);
		nlnf_at (12, 1.4375);
		nlnf_at (13, 2.5);
		/* a remote interrupt to s1.mac scheduled now, due during and after */
		peer = nlnf_mac ("s1");
		op_intrpt_schedule_remote (1.3125, 300, peer);
		op_intrpt_schedule_remote (2.625, 301, peer);
		/* a forced remote interrupt, during */
		op_intrpt_schedule_self (1.625, 40);
		}
	else if (NLNF_WHICH == 'e' || NLNF_WHICH == 'l' || NLNF_WHICH == 'm')
		{
		nlnf_outages ();
		nlnf_edges ();
		}
	else if (NLNF_WHICH == 'c')
		{
		op_intrpt_schedule_self (1.0, 501);		/* s1 disabled, then the link: Node and attached Links */
		op_intrpt_schedule_self (1.125, 502);	/* the link disabled again: its own row */
		op_intrpt_schedule_self (1.25, 503);	/* s0, never failed, enabled */
		op_intrpt_schedule_self (1.375, 504);	/* s1 disabled again */
		op_intrpt_schedule_self (2.0, 505);		/* s1 enabled, then the link */
		op_intrpt_schedule_self (2.125, 506);	/* the link enabled again */
		}
	}
if ((NLNF_WHICH == 'k' || NLNF_WHICH == 'd' || NLNF_WHICH == 'r') && strcmp (ndname, "s1") == 0)
	{
	if (strcmp (myname, "mac") == 0)
		{
		/* its own timers, scheduled before the failure: during, and after */
		op_intrpt_schedule_self (1.25, 125);
		op_intrpt_schedule_self (1.5, 150);
		op_intrpt_schedule_self (2.125, 210);
		op_intrpt_schedule_self (2.75, 250);
		}
	if (strcmp (myname, "bursty_gen") == 0)
		{
		/* a packet on a stream inside s1, to eth_mac_intf: arriving during, and after */
		op_pk_send_delayed (op_pk_create (64), 0, 1.375);
		op_pk_send_delayed (op_pk_create (64), 0, 2.375);
		}
	if (strcmp (myname, "eth_mac_intf") == 0)
		op_intrpt_schedule_self (2.125, 210);
	}
fflush (stdout);
