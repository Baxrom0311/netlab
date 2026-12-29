/* The function block of the node and link failure probe (findings K150, K152, K153, K154), as
 * NLNFmk.em.c writes it into NLNF<n>P and as sim/modules/model/tests/nlnf_probe.c compiles it
 * against this product's kernel.
 * PROVENANCE: ours (2026-12-28).  The interrupt line and the QUEUED line are those of the K154
 * probe that stood in ../k154-node-fail-intrpts/ (ours, never run); the rest is new.
 * NLNF_WHICH is the run's letter, a #define the generator puts in the header block. */

/* A frame of 390625 bits takes 2^-8 s at 100 Mbit/s, so with the link's delay of 2^-5 s every
 * instant this probe names is a binary fraction and "exactly at" means exactly. */
#define NLNF_BITS	390625
#define NLNF_LINK	"s0 <-> s1"

static int		nlnf_guard;
static double	nlnf_d = -1.0;		/* the link's delay, read at begsim or measured */
static double	nlnf_x = -1.0;		/* a frame's transmission time, the same */
static double	nlnf_rise = -1.0;	/* s1's receiver busy, rising and falling, for the control frame */
static double	nlnf_fall = -1.0;
static int		nlnf_planned;		/* the edge frames are scheduled */

static void
nlnf_name (Objid id, char* out)
	{
	strcpy (out, "?");
	if (id != OPC_OBJID_INVALID)
		op_ima_obj_attr_get (id, "name", out);
	}

/* the node of that name in my subnet */
static Objid
nlnf_node (const char* name)
	{
	Objid	sub = op_topo_parent (op_topo_parent (op_id_self ()));
	return op_id_from_name (sub, OPC_OBJTYPE_NDFIX, name);
	}

static Objid
nlnf_link (void)
	{
	Objid	sub = op_topo_parent (op_topo_parent (op_id_self ()));
	return op_id_from_name (sub, OPC_OBJMTYPE_LINK, NLNF_LINK);
	}

static Objid
nlnf_mac (const char* node)
	{
	return op_id_from_name (nlnf_node (node), OPC_OBJTYPE_QUEUE, "mac");
	}

static int
nlnf_cond (Objid id)
	{
	int	c = -9;
	if (id != OPC_OBJID_INVALID)
		op_ima_obj_attr_get (id, "condition", &c);
	return c;
	}

/* One line per interrupt: who, when, what, the source of a failure or recovery, and the
 * `condition' of my node and of the link at that instant. */
static void
nlnf_say (const char* ndname, const char* myname, const char* what)
	{
	int		itype, code = -1, strm = -1, stat = -1;
	char	src [128];

	strcpy (src, "-");
	itype = (int) op_intrpt_type ();
	if (itype == OPC_INTRPT_SELF || itype == OPC_INTRPT_REMOTE) code = op_intrpt_code ();
	if (itype == OPC_INTRPT_STRM) strm = op_intrpt_strm ();
	if (itype == OPC_INTRPT_STAT) stat = op_intrpt_stat ();
	if (itype == OPC_INTRPT_FAIL || itype == OPC_INTRPT_RECOVER) nlnf_name (op_intrpt_source (), src);
	printf ("NLNF %s node=%s module=%s t=%.17g type=%d code=%d strm=%d stat=%d src=%s cond=%d link=%d\n",
		what, ndname, myname, op_sim_time (), itype, code, strm, stat, src,
		nlnf_cond (op_topo_parent (op_id_self ())), nlnf_cond (nlnf_link ()));
	}

/* An ethernet_v2 frame of NLNF_BITS out of output stream `strm' (2 feeds hub_tx0 channel 0). */
static void
nlnf_send (const char* ndname, int strm, int tag)
	{
	Packet*	pk = op_pk_create_fmt ("ethernet_v2");
	op_pk_total_size_set (pk, NLNF_BITS);
	printf ("NLNF SEND node=%s tag=%d t=%.17g strm=%d\n", ndname, tag, op_sim_time (), strm);
	op_pk_send (pk, strm);
	}

/* A write of `condition', as oms_failrec_support.ex.c:549 and :656 make it, and the value read
 * back at once. */
static void
nlnf_write (Objid obj, int value)
	{
	char	name [128];

	nlnf_name (obj, name);
	printf ("NLNF WRITE obj=%s t=%.17g value=%d before=%d\n", name, op_sim_time (), value, nlnf_cond (obj));
	op_ima_obj_attr_set (obj, "condition", value);
	printf ("NLNF WROTE obj=%s t=%.17g after=%d\n", name, op_sim_time (), nlnf_cond (obj));
	}

/* Whether anything waits on each input stream, unread (op_strm_empty: this product has no
 * op_strm_pksize, and empty or not is the question). */
static void
nlnf_queued (const char* ndname, const char* myname, Objid me)
	{
	int		i, n, idx;
	Objid	s;

	/* only the streams that exist: an index with no stream is an error of its own */
	n = op_topo_assoc_count (me, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM);
	printf ("NLNF QUEUED node=%s module=%s t=%.17g instreams=%d :", ndname, myname, op_sim_time (), n);
	for (i = 0; i < n; i++)
		{
		s = op_topo_assoc (me, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, i);
		idx = -1;
		op_ima_obj_attr_get (s, "dest stream", &idx);
		if (idx >= 0) printf (" [%d]=%s", idx, op_strm_empty (idx) ? "empty" : "waiting");
		}
	printf ("\n");
	}

/* The link's delay and the frame's transmission time, from the objects themselves: hub_tx0's
 * channel 0 data rate, else the link's.  Printed, so that a run whose attributes did not take is
 * read as such. */
static void
nlnf_measure (Objid nd)
	{
	Objid	lk, tx, comp = OPC_OBJID_INVALID, ch = OPC_OBJID_INVALID;
	double	rate = -1.0, lrate = -1.0;

	lk = nlnf_link ();
	tx = op_id_from_name (nd, OPC_OBJTYPE_PTTX, "hub_tx0");
	/* The channel is a child of the transmitter's "channel" compound, the walk eth_mac_v2.pr.c:778 makes. */
	if (tx != OPC_OBJID_INVALID && op_ima_obj_attr_get (tx, "channel", &comp) != OPC_COMPCODE_FAILURE && comp != OPC_OBJID_INVALID)
		ch = op_topo_child (comp, OPC_OBJTYPE_PTTXCH, 0);
	if (ch != OPC_OBJID_INVALID) op_ima_obj_attr_get (ch, "data rate", &rate);
	if (lk != OPC_OBJID_INVALID)
		{
		op_ima_obj_attr_get (lk, "delay", &nlnf_d);
		op_ima_obj_attr_get (lk, "data rate", &lrate);
		}
	if (rate <= 0.0) rate = lrate;
	if (rate > 0.0) nlnf_x = NLNF_BITS / rate;
	printf ("NLNF CONFIG link_found=%d tx_found=%d ch_found=%d ch_rate=%.17g link_rate=%.17g delay=%.17g x=%.17g\n",
		(int) (lk != OPC_OBJID_INVALID), (int) (tx != OPC_OBJID_INVALID), (int) (ch != OPC_OBJID_INVALID),
		rate, lrate, nlnf_d, nlnf_x);
	}

/* Frame `tag' sent by s0.mac at `t' (self interrupt 1000 + tag).  The 'l' run sends only what
 * leaves before a failure or at a recovery, the 'm' run only what leaves while the link is down
 * (a send onto a disabled link may end the run, and would hide the rest); the 'e' run sends all. */
static void
nlnf_at (int tag, double t)
	{
	int	during = tag >= 5 && tag <= 10;

	if (NLNF_WHICH == 'l' && during) return;
	if (NLNF_WHICH == 'm' && !during && tag != 0) return;
	printf ("NLNF PLAN tag=%d t=%.17g\n", tag, t);
	op_intrpt_schedule_self (t, 1000 + tag);
	}

static int
nlnf_usable (double d, double x)
	{
	return d > 0.0 && x > 0.0 && d + x < 0.25;
	}

/* Five outages, failure at k s and recovery at k + 0.5 s, k = 1..5, and frames placed on their
 * edges (D the delay, X the transmission time; a frame occupies the receiver [send + D, send + D + X]):
 *   0  0.5               control, no outage near: sent by nlnf_outages, and timed by s1.mac
 *   1  F - D - X         last bit arrives exactly at the failure
 *   2  F - D - X/2       straddles the failure
 *   3  F - D             first bit arrives exactly at the failure
 *   4  F - D/2           in flight at the failure
 *   5  F                 sent at the failure instant (after the write: scheduled later)
 *   6  F + 1/16          sent and received inside the outage
 *   7  R - D - X/2       straddles the recovery
 *   8  R - D             first bit arrives exactly at the recovery
 *   9  R - D - X         last bit arrives exactly at the recovery
 *  10  R - D/2           sent inside, received after
 *  11  R                 sent at the recovery instant (after the write) */
static void
nlnf_outages (void)
	{
	int		k;

	for (k = 1; k <= 5; k++)
		{
		op_intrpt_schedule_self ((double) k, 100 + k);
		op_intrpt_schedule_self (k + 0.5, 200 + k);
		}
	nlnf_at (0, 0.5);
	}

/* The edge frames, once D and X are known: from the attributes at begsim, or else from the
 * control frame's reception (nlnf_timed), which comes 0.4 s before the first of them. */
static void
nlnf_edges (void)
	{
	double	d = nlnf_d, x = nlnf_x;

	if (nlnf_planned) return;
	if (!nlnf_usable (d, x))
		{
		printf ("NLNF PLAN deferred: delay=%.17g x=%.17g, waiting for the control frame\n", d, x);
		return;
		}
	nlnf_planned = 1;
	nlnf_at (1, 1.0 - d - x);
	nlnf_at (6, 1.0 + 0.0625);
	nlnf_at (11, 1.5);
	nlnf_at (2, 2.0 - d - x / 2);
	nlnf_at (8, 2.5 - d);
	nlnf_at (3, 3.0 - d);
	nlnf_at (7, 3.5 - d - x / 2);
	nlnf_at (4, 4.0 - d / 2);
	nlnf_at (10, 4.5 - d / 2);
	nlnf_at (5, 5.0);
	nlnf_at (9, 5.5 - d - x);
	}

/* s1.mac's receiver busy wire (instat 1): the control frame's first and last bit.  The delay and
 * transmission time they give are printed; if the attributes did not give usable ones, these are
 * used, and s0.mac is told to plan (remote interrupt 60, now). */
static void
nlnf_timed (double level)
	{
	if (nlnf_fall >= 0.0) return;
	if (level > 0.0 && nlnf_rise < 0.0)
		nlnf_rise = op_sim_time ();
	else if (level <= 0.0 && nlnf_rise >= 0.0)
		{
		nlnf_fall = op_sim_time ();
		printf ("NLNF MEASURED control frame first bit=%.17g last bit=%.17g delay=%.17g x=%.17g\n",
			nlnf_rise, nlnf_fall, nlnf_rise - 0.5, nlnf_fall - nlnf_rise);
		if (!nlnf_planned && (NLNF_WHICH == 'e' || NLNF_WHICH == 'l' || NLNF_WHICH == 'm'))
			{
			nlnf_d = nlnf_rise - 0.5;
			nlnf_x = nlnf_fall - nlnf_rise;
			op_intrpt_schedule_remote (op_sim_time (), 60, nlnf_mac ("s0"));
			}
		}
	}
