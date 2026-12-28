/* NLACmk.em.c - the reference side of the netlab validation cases `atm-uni-svc-call` and, since
 * 2026-12-25, `atm-cbr-ubr-priority` (`net2`, `probe2`, the same copies): private
 * copies of every ATM model the run names that the installation has never compiled, a link model
 * of our own, the three-node network and its probe list.  It runs NO simulation, and writes only
 * into the model directory, under names that start NLAC (anything else is refused).
 *
 * PROVENANCE: ours (2026-12-24), written against the reference simulator's External Model Access
 * API.  Taken unchanged apart from the program name in their messages: the process and node
 * copiers (copy_process, copy_node and their helpers) from ~/netlab-oracles/opnet/ema/src/nlvc/
 * NLVCmk.em.c, which has NLWDmk.em.c's (both ours); the props_* helpers, pb_position and sprobe
 * from sim/tools/opnet/probes/wlan-dcf-two-station/NLWDmk.em.c; lk_assign, write_link_model and
 * nt_position from ~/netlab-oracles/opnet/ema/src/nlptpq.em.c (ours).  app_params is written by
 * gen_app_compound.py beside this file.  The rest is new.
 *
 *   NLACmk.em.x proc  <in> <out> <want> [from=to ...] [drop=<child> ...]
 *                                                       a process model, the names it calls others
 *                                                       by renamed (child processes, external
 *                                                       files, op_pro_create strings); nothing else,
 *                                                       except that a drop= child is left out of the
 *                                                       declared list (see `drops` below)
 *   NLACmk.em.x node  <in> <out> <want> [from=to ...]   a node model, every module's process model
 *                                                       renamed; begsim toggle kept as read
 *   NLACmk.em.x link  <out>                             the point-to-point link model (see below)
 *   NLACmk.em.x net   <out> <src> <sw> <dst> <link> <rate bps> <delay s> <call start> <interarrival> <size> [<probe node>]
 *                                                       the network: nodes src, sw, dst, duplex links
 *                                                       src_sw and sw_dst, the source's application
 *   NLACmk.em.x probe <out>                             the probe list, same base name as the network
 *   NLACmk.em.x net2  <out> <src> <sw> <dst> <link> <access bps> <trunk bps> <delay s> <interarrival>
 *                     <transmission> <ubr start> <ubr size> <cbr start> <cbr size> [<probe node>]
 *                                                       atm-cbr-ubr-priority's network (2026-12-25):
 *                                                       nodes ubr, cbr, sw, dst (write_network2)
 *   NLACmk.em.x probe2 <out>                            its probe list
 *   NLACmk.em.x extcheck <net> <copy>... -- <req>... -- <own>...  after a prune: the copies' and the network's
 *                                                       external files, read back, against what the
 *                                                       pruned models declare (see ext_check)
 *
 * <want> is the number of renames that must happen; any other count and nothing is written.  The
 * three distribution arguments of `net` are whole specifications, e.g. "constant (0.1)".
 *
 * WHY THE LINK MODEL IS OUR OWN: nlptpq.em.c's measurement - an installed point-to-point link
 * model carries a package list a small scenario cannot link against.  Ours names only the
 * installation's own compiled stages dpt_txdel, dpt_propdel, error_zero_err and ecc_zero_err;
 * ATM_OC3's own dpt_ecc, dpt_error and ATM_adv's dpt_atm_ecc_v3 have no object.  No error is
 * modelled on either side.  `link_delay` is in the network's external file set for dpt_propdel.
 */
#include <opnet.h>
#include <ema.h>
#include <opnet_emadefs.h>
#include <opnet_constants.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

EMA_EXT_DECS

static EmaT_Model_Id	M;

static int	errors = 0;

static void
check (const char* what)
	{
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: %s FAILED: %s\n", what, EmaS_Error_Condition);
		errors++;
		}
	}

/* ===== begin: NLWDmk.em.c, process copies ===== */
/* ------------------------------------------------------------ process copies */

struct Rename { const char* from; const char* to; };

/* Declared children to leave out of a process copy (`drop=<name>`, the ORIGINAL name). The one
   allowance of rule 2 beyond renaming (oracle README, 2026-12-24): only a child the run provably
   never creates, and its op_pro_create strings are still renamed, so a reach fails by name. Each
   must be found exactly once in the list, or nothing is written. */
static const char*	drops [8];
static int			ndrops = 0;

/* External files the network itself declares besides link_delay (`net ... ext=<file>`). */
static const char*	net_ext [8];
static int			nnet_ext = 0;

/* A copy of `list` in which every element EQUAL to a `from` is its `to`. */
static Prg_List*
list_renamed (Prg_List* list, const struct Rename* r, int nr, const char* what, int* changed)
	{
	Prg_List*	out = (Prg_List *) prg_list_create ();
	int			n = (list != 0) ? prg_list_size (list) : 0, i, k;

	for (i = 0; i < n; i++)
		{
		const char*	s = (const char *) prg_list_access (list, i);
		const char*	t = s;

		for (k = 0; k < nr; k++)
			if (strcmp (s, r [k].from) == 0)
				t = r [k].to;
		if (t != s)
			{
			printf ("NLACmk:   %s: '%s' -> '%s'\n", what, s, t);
			(*changed)++;
			}
		prg_list_strings_append (out, (char *) t, PRGC_NIL);
		}
	return out;
	}

/* A copy of the code `list` in which, on every line that calls op_pro_create, the quoted name
   "from" is "to".  Nothing else in any line is touched. */
static Prg_List*
code_renamed (Prg_List* list, const struct Rename* r, int nr, const char* what, int* changed)
	{
	Prg_List*	out = (Prg_List *) prg_list_create ();
	int			n = (list != 0) ? prg_list_size (list) : 0, i, k;
	static char	line [8192], quoted [300];

	for (i = 0; i < n; i++)
		{
		const char*	s = (const char *) prg_list_access (list, i);

		if (strstr (s, "op_pro_create") == 0 || strlen (s) > 8000)
			{
			prg_list_strings_append (out, (char *) s, PRGC_NIL);
			continue;
			}
		strcpy (line, s);
		for (k = 0; k < nr; k++)
			{
			char*	p;

			sprintf (quoted, "\"%s\"", r [k].from);
			p = strstr (line, quoted);
			if (p != 0)
				{
				static char	rest [8192];

				strcpy (rest, p + strlen (quoted));
				sprintf (p, "\"%s\"%s", r [k].to, rest);
				printf ("NLACmk:   %s line %d: %s -> \"%s\"\n", what, i, quoted, r [k].to);
				(*changed)++;
				}
			}
		prg_list_strings_append (out, line, PRGC_NIL);
		}
	return out;
	}

/* Reads process model `in`, renames per `r`, optionally repairs the sink, writes `out`.
   `want` is how many renames must have happened: a copy that silently changed less would
   compile the installation's models after all. */
static int
copy_process (const char* in, const char* out, const struct Rename* r, int nr, int want, int repair_sink)
	{
	EmaT_Model_Id	m;
	Prg_List*		l;
	int				changed = 0, n, i;
	static const char*	blocks [] = { "function block", "header block", 0 };
	static const char*	execs []  = { "Enter Execs", "Exit Execs", 0 };

	m = Ema_Model_Read (MOD_PROCESS, (char *) in);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: cannot read process model '%s': %s\n", in, EmaS_Error_Condition);
		return 0;
		}
	printf ("NLACmk: read process model '%s'\n", in);

	l = 0;
	Ema_Model_Attr_Get (m, "child processes", COMP_CONTENTS, &l, EMAC_EOL);
	check ("reading child processes");
	printf ("NLACmk:   child processes: %d\n", l ? prg_list_size (l) : -1);
	if (ndrops > 0)
		{
		Prg_List*	kept = (Prg_List *) prg_list_create ();
		int			k, found [8] = { 0 }, cn = l ? prg_list_size (l) : 0;

		for (i = 0; i < cn; i++)
			{
			const char*	c = (const char *) prg_list_access (l, i);
			int			dropped = 0;

			for (k = 0; k < ndrops; k++)
				if (strcmp (c, drops [k]) == 0)
					{
					found [k]++;
					dropped = 1;
					printf ("NLACmk:   child process: '%s' DROPPED from the declared list\n", c);
					}
			if (!dropped)
				prg_list_strings_append (kept, (char *) c, PRGC_NIL);
			}
		for (k = 0; k < ndrops; k++)
			if (found [k] != 1)
				{
				printf ("NLACmk: drop '%s' matched %d declared children, not 1\n", drops [k], found [k]);
				errors++;
				}
		l = kept;
		printf ("NLACmk:   child processes kept: %d\n", prg_list_size (l));
		}
	Ema_Model_Attr_Set (m, "child processes", COMP_CONTENTS,
		list_renamed (l, r, nr, "child process", &changed), EMAC_EOL);
	check ("writing child processes");

	l = 0;
	Ema_Model_Attr_Get (m, "ext fileset", COMP_CONTENTS, &l, EMAC_EOL);
	check ("reading ext fileset");
	n = l ? prg_list_size (l) : -1;
	printf ("NLACmk:   external files: %d:", n);
	for (i = 0; i < n; i++)
		printf (" %s", (const char *) prg_list_access (l, i));
	printf ("\n");
	Ema_Model_Attr_Set (m, "ext fileset", COMP_CONTENTS,
		list_renamed (l, r, nr, "external file", &changed), EMAC_EOL);
	check ("writing ext fileset");

	for (i = 0; blocks [i] != 0; i++)
		{
		l = 0;
		Ema_Model_Attr_Get (m, (char *) blocks [i], COMP_CONTENTS, &l, EMAC_EOL);
		check (blocks [i]);
		Ema_Model_Attr_Set (m, (char *) blocks [i], COMP_CONTENTS,
			code_renamed (l, r, nr, blocks [i], &changed), EMAC_EOL);
		check (blocks [i]);
		}

	Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (OBJ_PR_STATE), &n, EMAC_EOL);
	printf ("NLACmk:   states: %d\n", n);
	for (i = 0; i < n; i++)
		{
		EmaT_Object_Id	st = Ema_Object_Nth (m, OBJ_PR_STATE, i);
		char			name [256], what [300];
		int				e;

		name [0] = '\0';
		Ema_Object_Attr_Get (m, st, "name", COMP_CONTENTS, name, EMAC_EOL);
		for (e = 0; execs [e] != 0; e++)
			{
			l = 0;
			EmaS_Oper_Status = EMAC_COMPCODE_SUCCESS;
			Ema_Object_Attr_Get (m, st, (char *) execs [e], COMP_CONTENTS, &l, EMAC_EOL);
			if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE || l == 0)
				continue;
			sprintf (what, "state %s %s", name, execs [e]);
			Ema_Object_Attr_Set (m, st, (char *) execs [e], COMP_CONTENTS,
				code_renamed (l, r, nr, what, &changed), EMAC_EOL);
			check (what);
			}
		}

	if (repair_sink)
		{
		EmaT_Object_Id	discard = EMAC_NULL_OBJ_ID, tr, src, dst;
		char			name [256];
		int				killed = 0;

		for (i = 0; i < n; i++)
			{
			EmaT_Object_Id	st = Ema_Object_Nth (m, OBJ_PR_STATE, i);

			name [0] = '\0';
			Ema_Object_Attr_Get (m, st, "name", COMP_CONTENTS, name, EMAC_EOL);
			if (strcmp (name, "DISCARD") == 0)
				discard = st;
			}
		Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (OBJ_PR_TRANS), &n, EMAC_EOL);
		for (i = n - 1; i >= 0 && discard != EMAC_NULL_OBJ_ID; i--)
			{
			tr = Ema_Object_Nth (m, OBJ_PR_TRANS, i);
			src = dst = EMAC_NULL_OBJ_ID;
			Ema_Object_Attr_Get (m, tr, "src state", COMP_CONTENTS, &src,
				"dest state", COMP_CONTENTS, &dst, EMAC_EOL);
			if (src == discard && dst != discard)
				{
				Ema_Object_Destroy (m, tr);
				if (EmaS_Oper_Status != EMAC_COMPCODE_FAILURE)
					killed++;
				}
			}
		printf ("NLACmk:   removed %d ambiguous transition(s) out of DISCARD\n", killed);
		if (killed != 1)
			{
			printf ("NLACmk: expected exactly one\n");
			errors++;
			}
		}

	if (changed != want)
		{
		printf ("NLACmk: '%s': %d rename(s), expected %d - NOT written\n", in, changed, want);
		errors++;
		return 0;
		}
	if (errors)
		return 0;
	if (Ema_Model_Write (m, (char *) out) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: write of %s failed: %s\n", out, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLACmk: wrote %s.pr.m (%d rename(s))\n", out, changed);
	return 1;
	}

/* ===== end: NLWDmk.em.c ===== */

static const char*
renamed (const char* s, const struct Rename* r, int nr)
	{
	int	k;

	for (k = 0; k < nr; k++)
		if (strcmp (s, r [k].from) == 0)
			return r [k].to;
	return 0;
	}

static int
copy_node (const char* in, const char* out, const struct Rename* r, int nr, int want)
	{
	EmaT_Model_Id		m;
	int					changed = 0, t, n, i;
	static const EmaT_Object_Type	types [] = { OBJ_ND_PROCESSOR, OBJ_ND_QUEUE };
	static const char*	kinds [] = { "processor", "queue" };

	m = Ema_Model_Read (MOD_NODE, (char *) in);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: cannot read node model '%s': %s\n", in, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLACmk: read node model '%s'\n", in);
	for (t = 0; t < 2; t++)
		{
		n = 0;
		Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (types [t]), &n, EMAC_EOL);
		for (i = 0; i < n; i++)
			{
			EmaT_Object_Id	mod = Ema_Object_Nth (m, types [t], i);
			char			name [256], pm [256];
			const char*		to;
			int				beg = -1, beg2 = -1;

			name [0] = pm [0] = '\0';
			Ema_Object_Attr_Get (m, mod, "name", COMP_CONTENTS, name, EMAC_EOL);
			Ema_Object_Attr_Get (m, mod, "process model", COMP_CONTENTS, pm, EMAC_EOL);
			check ("process model");
			to = renamed (pm, r, nr);
			if (to == 0)
				{
				printf ("NLACmk:   %s '%s' runs '%s' (left)\n", kinds [t], name, pm);
				continue;
				}
			Ema_Object_Attr_Get (m, mod, "begsim intrpt", COMP_TOGGLE, &beg, EMAC_EOL);
			check ("reading begsim intrpt");
			Ema_Object_Attr_Set (m, mod, "process model", COMP_CONTENTS, (char *) to, EMAC_EOL);
			check ("process model");
			/* A module whose process model is replaced through EMA can lose its begsim
			   interrupt (met on the token-ring probe): put back exactly what was read. */
			Ema_Object_Attr_Set (m, mod, "begsim intrpt", COMP_TOGGLE, beg, EMAC_EOL);
			check ("begsim intrpt");
			pm [0] = '\0';
			Ema_Object_Attr_Get (m, mod, "process model", COMP_CONTENTS, pm, EMAC_EOL);
			Ema_Object_Attr_Get (m, mod, "begsim intrpt", COMP_TOGGLE, &beg2, EMAC_EOL);
			printf ("NLACmk:   %s '%s' now runs '%s'; begsim intrpt toggle %d before, %d after\n",
				kinds [t], name, pm, beg, beg2);
			if (strcmp (pm, to) == 0 && beg == beg2)
				changed++;
			else
				errors++;
			}
		}
	if (changed != want || errors)
		{
		printf ("NLACmk: node '%s': %d rename(s), expected %d, %d error(s) - NOT written\n", in, changed, want, errors);
		errors++;
		return 0;
		}
	if (Ema_Model_Write (m, (char *) out) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: write of %s failed: %s\n", out, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLACmk: wrote %s.nd.m (%d rename(s))\n", out, changed);
	return 1;
	}


/* ----------------------------------------------------------------- helpers */

/* properties object for a string-valued attribute (EMA "data type" 3) */
static EmaT_Object_Id
props_string (void)
	{
	EmaT_Object_Id	p;
	Prg_List*		c;

	p = Ema_Object_Create (M, OBJ_ATTR_PROPS);
	c = (Prg_List *) prg_list_create ();
	Ema_Object_Attr_Set (M, p,
		"units",						COMP_CONTENTS,		"",
		"default value",				COMP_CONTENTS_TYPE,	EMAC_STRING,
		"default value",				COMP_CONTENTS,		"",
		"comments",						COMP_CONTENTS,		c,
		"symbol map list",				COMP_INTENDED,		EMAC_DISABLED,
		"flags",						COMP_CONTENTS,		0,
		"data type",					COMP_CONTENTS,		3,
		"count properties",				COMP_INTENDED,		EMAC_DISABLED,
		"list attribute definitions",	COMP_INTENDED,		EMAC_DISABLED,
		EMAC_EOL);
	return p;
	}

/* properties object for an integer-valued attribute (EMA "data type" 0) */
static EmaT_Object_Id
props_int (void)
	{
	EmaT_Object_Id	p;
	Prg_List*		c;

	p = Ema_Object_Create (M, OBJ_ATTR_PROPS);
	c = (Prg_List *) prg_list_create ();
	Ema_Object_Attr_Set (M, p,
		"units",						COMP_CONTENTS,		"",
		"default value",				COMP_CONTENTS_TYPE,	EMAC_INTEGER,
		"default value",				COMP_CONTENTS,		0,
		"comments",						COMP_CONTENTS,		c,
		"symbol map list",				COMP_INTENDED,		EMAC_DISABLED,
		"flags",						COMP_CONTENTS,		0,
		"data type",					COMP_CONTENTS,		0,
		"count properties",				COMP_INTENDED,		EMAC_DISABLED,
		"list attribute definitions",	COMP_INTENDED,		EMAC_DISABLED,
		EMAC_EOL);
	return p;
	}

/* properties object for a compound attribute (EMA "data type" 5) */
static EmaT_Object_Id
props_compound (void)
	{
	EmaT_Object_Id	p;
	Prg_List*		c;

	p = Ema_Object_Create (M, OBJ_ATTR_PROPS);
	c = (Prg_List *) prg_list_create ();
	Ema_Object_Attr_Set (M, p,
		"units",						COMP_CONTENTS,		"",
		"default value",				COMP_INTENDED,		EMAC_DISABLED,
		"comments",						COMP_CONTENTS,		c,
		"symbol map list",				COMP_INTENDED,		EMAC_DISABLED,
		"flags",						COMP_CONTENTS,		0,
		"data type",					COMP_CONTENTS,		5,
		"count properties",				COMP_INTENDED,		EMAC_DISABLED,
		"list attribute definitions",	COMP_INTENDED,		EMAC_DISABLED,
		EMAC_EOL);
	return p;
	}

static EmaT_Object_Id
position (double x, double y)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (M, OBJ_NT_POS);
	Ema_Object_Attr_Set (M, o,
		"x",	COMP_CONTENTS,	x,
		"y",	COMP_CONTENTS,	y,
		EMAC_EOL);
	return o;
	}

/* properties object for a double-valued module attribute (EMA data type 1) */
static EmaT_Object_Id
props_double (void)
	{
	EmaT_Object_Id	p;
	Prg_List*		c;

	p = Ema_Object_Create (M, OBJ_ATTR_PROPS);
	c = (Prg_List *) prg_list_create ();
	Ema_Object_Attr_Set (M, p,
		"units",						COMP_CONTENTS,		"",
		"default value",				COMP_CONTENTS_TYPE,	EMAC_DOUBLE,
		"default value",				COMP_CONTENTS,		(double) 0,
		"comments",						COMP_CONTENTS,		c,
		"symbol map list",				COMP_INTENDED,		EMAC_DISABLED,
		"flags",						COMP_CONTENTS,		0,
		"data type",					COMP_CONTENTS,		1,
		"count properties",				COMP_INTENDED,		EMAC_DISABLED,
		"list attribute definitions",	COMP_INTENDED,		EMAC_DISABLED,
		EMAC_EOL);
	return p;
	}

static EmaT_Object_Id
nt_position (double x, double y)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (M, OBJ_NT_POS);
	Ema_Object_Attr_Set (M, o,
		"x",	COMP_CONTENTS,	x,
		"y",	COMP_CONTENTS,	y,
		EMAC_EOL);
	return o;
	}

static EmaT_Object_Id
pb_position (EmaT_Model_Id pm, double x, double y)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (pm, OBJ_PB_POS);
	Ema_Object_Attr_Set (pm, o,
		"x",	COMP_CONTENTS,	x,
		"y",	COMP_CONTENTS,	y,
		EMAC_EOL);
	return o;
	}

static int	pb_y = 0;

static void
sprobe (EmaT_Model_Id pm, const char* name, const char* subnet, const char* node,
	const char* module, const char* group, const char* stat)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (pm, OBJ_PB_SPROBE);
	Ema_Object_Attr_Set (pm, o,
		"name",			COMP_CONTENTS,	name,
		"subnet",		COMP_CONTENTS,	subnet,
		"node",			COMP_CONTENTS,	node,
		"module",		COMP_CONTENTS,	module,
		"group",		COMP_CONTENTS,	group,
		"statistic",	COMP_CONTENTS,	stat,
		"vector data",	COMP_TOGGLE,	EMAC_ENABLED,
		"capture mode",	COMP_CONTENTS,	"normal",
		"scalar data",	COMP_TOGGLE,	EMAC_DISABLED,
		"draw style",	COMP_CONTENTS,	"linear",
		"pos",			COMP_CONTENTS,	pb_position (pm, 50.0, (double) (pb_y += 40)),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("NLACmk: sprobe '%s' failed: %s\n", name, EmaS_Error_Condition);
	}


/* ===== begin: written by gen_app_compound.py from ref_prm_defaults.inc - do not edit ===== */
/* `ATM Application Parameters` of ams_traf_gen_v3: its declared default, 54 leaves, with the
   five arguments in place of their defaults. */
static EmaT_Object_Id
app_params (const char* call_start, const char* interarrival, const char* pksize, const char* transmission,
	const char* category)
	{
	EmaT_Object_Id	v1, v3, v5, v7, v9, v11, v13, v15, v17, v19, v21, v23, v25, v27, v29, v31, v33, r2, r4, r6, r8, r10, r12, r14, r16, r18, r20, r22, r24, r26, r28, r30, r32, r34;

	v1 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r2 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	v3 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r4 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r4, "Packet Interarrival Time", props_string ());
	Ema_Object_Attr_Set (M, r4, "Packet Interarrival Time", COMP_PROMOTE, EMAC_DISABLED, "Packet Interarrival Time", COMP_CONTENTS, (char *) interarrival, EMAC_EOL);
	check ("Packet Interarrival Time");
	Ema_Object_Prom_Attr_Set (M, r4, "Packet Size", props_string ());
	Ema_Object_Attr_Set (M, r4, "Packet Size", COMP_PROMOTE, EMAC_DISABLED, "Packet Size", COMP_CONTENTS, (char *) pksize, EMAC_EOL);
	check ("Packet Size");
	Ema_Object_Prom_Attr_Set (M, r4, "Call Start Time", props_string ());
	Ema_Object_Attr_Set (M, r4, "Call Start Time", COMP_PROMOTE, EMAC_DISABLED, "Call Start Time", COMP_CONTENTS, (char *) call_start, EMAC_EOL);
	check ("Call Start Time");
	Ema_Object_Prom_Attr_Set (M, r4, "Call Duration", props_string ());
	Ema_Object_Attr_Set (M, r4, "Call Duration", COMP_PROMOTE, EMAC_DISABLED, "Call Duration", COMP_CONTENTS, "constant (300)", EMAC_EOL);
	check ("Call Duration");
	Ema_Object_Prom_Attr_Set (M, r4, "Transmission Size", props_string ());
	Ema_Object_Attr_Set (M, r4, "Transmission Size", COMP_PROMOTE, EMAC_DISABLED, "Transmission Size", COMP_CONTENTS, (char *) transmission, EMAC_EOL);
	check ("Transmission Size");
	Ema_Object_Prom_Attr_Set (M, r4, "Call Interarrival Time", props_string ());
	Ema_Object_Attr_Set (M, r4, "Call Interarrival Time", COMP_PROMOTE, EMAC_DISABLED, "Call Interarrival Time", COMP_CONTENTS, "exponential (50)", EMAC_EOL);
	check ("Call Interarrival Time");
	Ema_Object_Attr_Set (M, v3, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v3, "list", COMP_ARRAY_CONTENTS (0), r4, EMAC_EOL);
	check ("compound Arrival Parameters");
	Ema_Object_Prom_Attr_Set (M, r2, "Arrival Parameters", props_compound ());
	Ema_Object_Attr_Set (M, r2, "Arrival Parameters", COMP_PROMOTE, EMAC_DISABLED, "Arrival Parameters", COMP_CONTENTS, v3, EMAC_EOL);
	check ("Arrival Parameters");
	v5 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r6 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	v7 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r8 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r8, "Traffic Subtype", props_int ());
	Ema_Object_Attr_Set (M, r8, "Traffic Subtype", COMP_PROMOTE, EMAC_DISABLED, "Traffic Subtype", COMP_CONTENTS, (int) -1, EMAC_EOL);
	check ("Traffic Subtype");
	Ema_Object_Prom_Attr_Set (M, r8, "CBR", props_double ());
	Ema_Object_Attr_Set (M, r8, "CBR", COMP_PROMOTE, EMAC_DISABLED, "CBR", COMP_CONTENTS, (double) 0.0, EMAC_EOL);
	check ("CBR");
	Ema_Object_Prom_Attr_Set (M, r8, "SDT block size", props_int ());
	Ema_Object_Attr_Set (M, r8, "SDT block size", COMP_PROMOTE, EMAC_DISABLED, "SDT block size", COMP_CONTENTS, (int) 0, EMAC_EOL);
	check ("SDT block size");
	Ema_Object_Prom_Attr_Set (M, r8, "PFC payload size", props_int ());
	Ema_Object_Attr_Set (M, r8, "PFC payload size", COMP_PROMOTE, EMAC_DISABLED, "PFC payload size", COMP_CONTENTS, (int) 0, EMAC_EOL);
	check ("PFC payload size");
	Ema_Object_Prom_Attr_Set (M, r8, "FEC", props_int ());
	Ema_Object_Attr_Set (M, r8, "FEC", COMP_PROMOTE, EMAC_DISABLED, "FEC", COMP_CONTENTS, (int) 0, EMAC_EOL);
	check ("FEC");
	Ema_Object_Attr_Set (M, v7, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v7, "list", COMP_ARRAY_CONTENTS (0), r8, EMAC_EOL);
	check ("compound AAL 1");
	Ema_Object_Prom_Attr_Set (M, r6, "AAL 1", props_compound ());
	Ema_Object_Attr_Set (M, r6, "AAL 1", COMP_PROMOTE, EMAC_DISABLED, "AAL 1", COMP_CONTENTS, v7, EMAC_EOL);
	check ("AAL 1");
	v9 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r10 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r10, "Peak Cell Rate", props_double ());
	Ema_Object_Attr_Set (M, r10, "Peak Cell Rate", COMP_PROMOTE, EMAC_DISABLED, "Peak Cell Rate", COMP_CONTENTS, (double) 0.0, EMAC_EOL);
	check ("Peak Cell Rate");
	Ema_Object_Attr_Set (M, v9, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v9, "list", COMP_ARRAY_CONTENTS (0), r10, EMAC_EOL);
	check ("compound AAL 2");
	Ema_Object_Prom_Attr_Set (M, r6, "AAL 2", props_compound ());
	Ema_Object_Attr_Set (M, r6, "AAL 2", COMP_PROMOTE, EMAC_DISABLED, "AAL 2", COMP_CONTENTS, v9, EMAC_EOL);
	check ("AAL 2");
	v11 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r12 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r12, "MID range", props_int ());
	Ema_Object_Attr_Set (M, r12, "MID range", COMP_PROMOTE, EMAC_DISABLED, "MID range", COMP_CONTENTS, (int) 0, EMAC_EOL);
	check ("MID range");
	Ema_Object_Attr_Set (M, v11, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v11, "list", COMP_ARRAY_CONTENTS (0), r12, EMAC_EOL);
	check ("compound AAL 34");
	Ema_Object_Prom_Attr_Set (M, r6, "AAL 34", props_compound ());
	Ema_Object_Attr_Set (M, r6, "AAL 34", COMP_PROMOTE, EMAC_DISABLED, "AAL 34", COMP_CONTENTS, v11, EMAC_EOL);
	check ("AAL 34");
	v13 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r14 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r14, "aal 5 status", props_int ());
	Ema_Object_Attr_Set (M, r14, "aal 5 status", COMP_PROMOTE, EMAC_DISABLED, "aal 5 status", COMP_CONTENTS, (int) 1, EMAC_EOL);
	check ("aal 5 status");
	Ema_Object_Prom_Attr_Set (M, r14, "SSCOP Status", props_int ());
	Ema_Object_Attr_Set (M, r14, "SSCOP Status", COMP_PROMOTE, EMAC_DISABLED, "SSCOP Status", COMP_CONTENTS, (int) 0, EMAC_EOL);
	check ("SSCOP Status");
	Ema_Object_Attr_Set (M, v13, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v13, "list", COMP_ARRAY_CONTENTS (0), r14, EMAC_EOL);
	check ("compound AAL 5");
	Ema_Object_Prom_Attr_Set (M, r6, "AAL 5", props_compound ());
	Ema_Object_Attr_Set (M, r6, "AAL 5", COMP_PROMOTE, EMAC_DISABLED, "AAL 5", COMP_CONTENTS, v13, EMAC_EOL);
	check ("AAL 5");
	Ema_Object_Attr_Set (M, v5, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v5, "list", COMP_ARRAY_CONTENTS (0), r6, EMAC_EOL);
	check ("compound AAL Parameters");
	Ema_Object_Prom_Attr_Set (M, r2, "AAL Parameters", props_compound ());
	Ema_Object_Attr_Set (M, r2, "AAL Parameters", COMP_PROMOTE, EMAC_DISABLED, "AAL Parameters", COMP_CONTENTS, v5, EMAC_EOL);
	check ("AAL Parameters");
	Ema_Object_Prom_Attr_Set (M, r2, "Destination Address", props_int ());
	Ema_Object_Attr_Set (M, r2, "Destination Address", COMP_PROMOTE, EMAC_DISABLED, "Destination Address", COMP_CONTENTS, (int) -2, EMAC_EOL);
	check ("Destination Address");
	v15 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r16 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r16, "Category", props_string ());
	Ema_Object_Attr_Set (M, r16, "Category", COMP_PROMOTE, EMAC_DISABLED, "Category", COMP_CONTENTS, (char *) category, EMAC_EOL);
	check ("Category");
	v17 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r18 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	v19 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r20 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r20, "Incoming", props_double ());
	Ema_Object_Attr_Set (M, r20, "Incoming", COMP_PROMOTE, EMAC_DISABLED, "Incoming", COMP_CONTENTS, (double) 1.0, EMAC_EOL);
	check ("Incoming");
	Ema_Object_Prom_Attr_Set (M, r20, "Outgoing", props_double ());
	Ema_Object_Attr_Set (M, r20, "Outgoing", COMP_PROMOTE, EMAC_DISABLED, "Outgoing", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing");
	Ema_Object_Prom_Attr_Set (M, r20, "CDVT", props_double ());
	Ema_Object_Attr_Set (M, r20, "CDVT", COMP_PROMOTE, EMAC_DISABLED, "CDVT", COMP_CONTENTS, (double) 1.0, EMAC_EOL);
	check ("CDVT");
	Ema_Object_Prom_Attr_Set (M, r20, "Incoming CLP=0", props_double ());
	Ema_Object_Attr_Set (M, r20, "Incoming CLP=0", COMP_PROMOTE, EMAC_DISABLED, "Incoming CLP=0", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Incoming CLP=0");
	Ema_Object_Prom_Attr_Set (M, r20, "Outgoing CLP=0", props_double ());
	Ema_Object_Attr_Set (M, r20, "Outgoing CLP=0", COMP_PROMOTE, EMAC_DISABLED, "Outgoing CLP=0", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing CLP=0");
	Ema_Object_Attr_Set (M, v19, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v19, "list", COMP_ARRAY_CONTENTS (0), r20, EMAC_EOL);
	check ("compound PCR");
	Ema_Object_Prom_Attr_Set (M, r18, "PCR", props_compound ());
	Ema_Object_Attr_Set (M, r18, "PCR", COMP_PROMOTE, EMAC_DISABLED, "PCR", COMP_CONTENTS, v19, EMAC_EOL);
	check ("PCR");
	v21 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r22 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r22, "Incoming", props_double ());
	Ema_Object_Attr_Set (M, r22, "Incoming", COMP_PROMOTE, EMAC_DISABLED, "Incoming", COMP_CONTENTS, (double) 0.0, EMAC_EOL);
	check ("Incoming");
	Ema_Object_Prom_Attr_Set (M, r22, "Outgoing", props_double ());
	Ema_Object_Attr_Set (M, r22, "Outgoing", COMP_PROMOTE, EMAC_DISABLED, "Outgoing", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing");
	Ema_Object_Attr_Set (M, v21, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v21, "list", COMP_ARRAY_CONTENTS (0), r22, EMAC_EOL);
	check ("compound MCR");
	Ema_Object_Prom_Attr_Set (M, r18, "MCR", props_compound ());
	Ema_Object_Attr_Set (M, r18, "MCR", COMP_PROMOTE, EMAC_DISABLED, "MCR", COMP_CONTENTS, v21, EMAC_EOL);
	check ("MCR");
	v23 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r24 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r24, "Incoming", props_double ());
	Ema_Object_Attr_Set (M, r24, "Incoming", COMP_PROMOTE, EMAC_DISABLED, "Incoming", COMP_CONTENTS, (double) 0.5, EMAC_EOL);
	check ("Incoming");
	Ema_Object_Prom_Attr_Set (M, r24, "Outgoing", props_double ());
	Ema_Object_Attr_Set (M, r24, "Outgoing", COMP_PROMOTE, EMAC_DISABLED, "Outgoing", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing");
	Ema_Object_Prom_Attr_Set (M, r24, "Incoming CLP=0", props_double ());
	Ema_Object_Attr_Set (M, r24, "Incoming CLP=0", COMP_PROMOTE, EMAC_DISABLED, "Incoming CLP=0", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Incoming CLP=0");
	Ema_Object_Prom_Attr_Set (M, r24, "Outgoing CLP=0", props_double ());
	Ema_Object_Attr_Set (M, r24, "Outgoing CLP=0", COMP_PROMOTE, EMAC_DISABLED, "Outgoing CLP=0", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing CLP=0");
	Ema_Object_Attr_Set (M, v23, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v23, "list", COMP_ARRAY_CONTENTS (0), r24, EMAC_EOL);
	check ("compound SCR");
	Ema_Object_Prom_Attr_Set (M, r18, "SCR", props_compound ());
	Ema_Object_Attr_Set (M, r18, "SCR", COMP_PROMOTE, EMAC_DISABLED, "SCR", COMP_CONTENTS, v23, EMAC_EOL);
	check ("SCR");
	v25 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r26 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r26, "Incoming", props_double ());
	Ema_Object_Attr_Set (M, r26, "Incoming", COMP_PROMOTE, EMAC_DISABLED, "Incoming", COMP_CONTENTS, (double) 10.0, EMAC_EOL);
	check ("Incoming");
	Ema_Object_Prom_Attr_Set (M, r26, "Outgoing", props_double ());
	Ema_Object_Attr_Set (M, r26, "Outgoing", COMP_PROMOTE, EMAC_DISABLED, "Outgoing", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing");
	Ema_Object_Prom_Attr_Set (M, r26, "Incoming CLP=0", props_double ());
	Ema_Object_Attr_Set (M, r26, "Incoming CLP=0", COMP_PROMOTE, EMAC_DISABLED, "Incoming CLP=0", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Incoming CLP=0");
	Ema_Object_Prom_Attr_Set (M, r26, "Outgoing CLP=0", props_double ());
	Ema_Object_Attr_Set (M, r26, "Outgoing CLP=0", COMP_PROMOTE, EMAC_DISABLED, "Outgoing CLP=0", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing CLP=0");
	Ema_Object_Attr_Set (M, v25, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v25, "list", COMP_ARRAY_CONTENTS (0), r26, EMAC_EOL);
	check ("compound MBS");
	Ema_Object_Prom_Attr_Set (M, r18, "MBS", props_compound ());
	Ema_Object_Attr_Set (M, r18, "MBS", COMP_PROMOTE, EMAC_DISABLED, "MBS", COMP_CONTENTS, v25, EMAC_EOL);
	check ("MBS");
	Ema_Object_Attr_Set (M, v17, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v17, "list", COMP_ARRAY_CONTENTS (0), r18, EMAC_EOL);
	check ("compound Requested Traffic Contract");
	Ema_Object_Prom_Attr_Set (M, r16, "Requested Traffic Contract", props_compound ());
	Ema_Object_Attr_Set (M, r16, "Requested Traffic Contract", COMP_PROMOTE, EMAC_DISABLED, "Requested Traffic Contract", COMP_CONTENTS, v17, EMAC_EOL);
	check ("Requested Traffic Contract");
	v27 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r28 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	v29 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r30 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r30, "Incoming", props_double ());
	Ema_Object_Attr_Set (M, r30, "Incoming", COMP_PROMOTE, EMAC_DISABLED, "Incoming", COMP_CONTENTS, (double) 1000.0, EMAC_EOL);
	check ("Incoming");
	Ema_Object_Prom_Attr_Set (M, r30, "Outgoing", props_double ());
	Ema_Object_Attr_Set (M, r30, "Outgoing", COMP_PROMOTE, EMAC_DISABLED, "Outgoing", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing");
	Ema_Object_Attr_Set (M, v29, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v29, "list", COMP_ARRAY_CONTENTS (0), r30, EMAC_EOL);
	check ("compound ppCDV");
	Ema_Object_Prom_Attr_Set (M, r28, "ppCDV", props_compound ());
	Ema_Object_Attr_Set (M, r28, "ppCDV", COMP_PROMOTE, EMAC_DISABLED, "ppCDV", COMP_CONTENTS, v29, EMAC_EOL);
	check ("ppCDV");
	v31 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r32 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r32, "Incoming", props_double ());
	Ema_Object_Attr_Set (M, r32, "Incoming", COMP_PROMOTE, EMAC_DISABLED, "Incoming", COMP_CONTENTS, (double) 5000.0, EMAC_EOL);
	check ("Incoming");
	Ema_Object_Prom_Attr_Set (M, r32, "Outgoing", props_double ());
	Ema_Object_Attr_Set (M, r32, "Outgoing", COMP_PROMOTE, EMAC_DISABLED, "Outgoing", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing");
	Ema_Object_Attr_Set (M, v31, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v31, "list", COMP_ARRAY_CONTENTS (0), r32, EMAC_EOL);
	check ("compound maxCTD");
	Ema_Object_Prom_Attr_Set (M, r28, "maxCTD", props_compound ());
	Ema_Object_Attr_Set (M, r28, "maxCTD", COMP_PROMOTE, EMAC_DISABLED, "maxCTD", COMP_CONTENTS, v31, EMAC_EOL);
	check ("maxCTD");
	v33 = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	r34 = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, r34, "Incoming", props_double ());
	Ema_Object_Attr_Set (M, r34, "Incoming", COMP_PROMOTE, EMAC_DISABLED, "Incoming", COMP_CONTENTS, (double) -1.0, EMAC_EOL);
	check ("Incoming");
	Ema_Object_Prom_Attr_Set (M, r34, "Outgoing", props_double ());
	Ema_Object_Attr_Set (M, r34, "Outgoing", COMP_PROMOTE, EMAC_DISABLED, "Outgoing", COMP_CONTENTS, (double) -2.0, EMAC_EOL);
	check ("Outgoing");
	Ema_Object_Attr_Set (M, v33, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v33, "list", COMP_ARRAY_CONTENTS (0), r34, EMAC_EOL);
	check ("compound CLR");
	Ema_Object_Prom_Attr_Set (M, r28, "CLR", props_compound ());
	Ema_Object_Attr_Set (M, r28, "CLR", COMP_PROMOTE, EMAC_DISABLED, "CLR", COMP_CONTENTS, v33, EMAC_EOL);
	check ("CLR");
	Ema_Object_Attr_Set (M, v27, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v27, "list", COMP_ARRAY_CONTENTS (0), r28, EMAC_EOL);
	check ("compound Requested QoS");
	Ema_Object_Prom_Attr_Set (M, r16, "Requested QoS", props_compound ());
	Ema_Object_Attr_Set (M, r16, "Requested QoS", COMP_PROMOTE, EMAC_DISABLED, "Requested QoS", COMP_CONTENTS, v27, EMAC_EOL);
	check ("Requested QoS");
	Ema_Object_Attr_Set (M, v15, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v15, "list", COMP_ARRAY_CONTENTS (0), r16, EMAC_EOL);
	check ("compound Traffic Contract");
	Ema_Object_Prom_Attr_Set (M, r2, "Traffic Contract", props_compound ());
	Ema_Object_Attr_Set (M, r2, "Traffic Contract", COMP_PROMOTE, EMAC_DISABLED, "Traffic Contract", COMP_CONTENTS, v15, EMAC_EOL);
	check ("Traffic Contract");
	Ema_Object_Attr_Set (M, v1, "count", COMP_CONTENTS, 1, EMAC_EOL);
	Ema_Object_Attr_Set (M, v1, "list", COMP_ARRAY_CONTENTS (0), r2, EMAC_EOL);
	check ("compound ATM Application Parameters");
	return v1;
	}
/* ===== end: gen_app_compound.py ===== */

/* ------------------------------------------------------------- link model */

/* a link-model attribute assignment.  `op` is 3 for "set inside the model"
 * (fixed) and 2 for "promote" (still settable on the link object). */
static EmaT_Object_Id
lk_assign (EmaT_Model_Id m, const char* name, int op, int ema_type, int type_code,
	const char* sval, double dval, int ival, int is_symbol)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (m, OBJ_LNK_ATTR_ASSGN);
	Ema_Object_Attr_Set (m, o,
		"name",			COMP_CONTENTS,	(char *) name,
		"operation",	COMP_CONTENTS,	op,
		EMAC_EOL);
	if (is_symbol)
		Ema_Object_Attr_Set (m, o,
			"value",	COMP_CONTENTS_TYPE,		ema_type,
			"value",	COMP_CONTENTS_SYMBOL,	(char *) sval,
			EMAC_EOL);
	else if (ema_type == EMAC_DOUBLE)
		Ema_Object_Attr_Set (m, o,
			"value",	COMP_CONTENTS_TYPE,	ema_type,
			"value",	COMP_CONTENTS,		dval,
			EMAC_EOL);
	else if (ema_type == EMAC_INTEGER || ema_type == EMAC_COLOR)
		Ema_Object_Attr_Set (m, o,
			"value",	COMP_CONTENTS_TYPE,	ema_type,
			"value",	COMP_CONTENTS,		ival,
			EMAC_EOL);
	else if (ema_type == EMAC_TOGGLE)
		Ema_Object_Attr_Set (m, o,
			"value",	COMP_CONTENTS_TYPE,	ema_type,
			"value",	COMP_TOGGLE,		ival ? EMAC_ENABLED : EMAC_DISABLED,
			EMAC_EOL);
	else
		Ema_Object_Attr_Set (m, o,
			"value",	COMP_CONTENTS_TYPE,	ema_type,
			"value",	COMP_CONTENTS,		(char *) sval,
			EMAC_EOL);
	Ema_Object_Attr_Set (m, o,
		"type",			COMP_CONTENTS,	type_code,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("NLACmk: link attr '%s' failed: %s\n", name, EmaS_Error_Condition);
	return o;
	}

/* Writes a MINIMAL duplex/simplex point-to-point link model.
 *
 * WHY a link model of our own instead of the installed `ppp_adv`: a link model
 * carries a list of the model packages it supports, and the installed
 * point-to-point one lists the whole IP/MPLS/UMTS/background-utilisation set.
 * MEASURED: a scenario whose only other models are two small node models of
 * ours cannot link its object repository against that list - the build of the
 * network's own library ends in 67 unresolved externals (ip_nat, ip_firewall,
 * umts_gtp_support, apptrack, oms_sv, oms_rr, Oms_Ot_*, Oms_Sim_Attr_*) and the
 * run aborts in the repository loader before a single event.  The shipped
 * scenarios that use that link model all contain a router or host node model
 * that drags those packages in.  A model created from scratch carries no
 * package list, which is the fix.
 *
 * It is not a lighter copy of the installed model's BEHAVIOUR: the two
 * transmission/propagation pipeline stages chosen here are the installation's
 * own plain ones, and the delay they compute is identical to the
 * background-utilisation variants' - both set OPC_TDA_PT_TX_DELAY to
 * (packet bits / channel data rate) and OPC_TDA_PT_PROP_DELAY to the link's
 * own `delay`, and the extra term the bgutil variants add is a background-
 * utilisation delay that is zero with no background load configured.  Errors
 * are off on both (`error_zero_err`), so nothing is lost either way.
 */
static int
write_link_model (const char* base)
	{
	EmaT_Model_Id	m;
	EmaT_Object_Id	asg [24];
	Prg_List*		comments;
	Prg_List*		keywords;
	int				na = 0, i;

	m = Ema_Model_Create (MOD_LINK);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: cannot create link model: %s\n", EmaS_Error_Condition);
		return 0;
		}

	/* the three that decide the physics, promoted so the scenario sets them */
	asg [na++] = lk_assign (m, "data rate",		2, EMAC_DOUBLE,   1, 0, 1000000.0, 0, 0);
	asg [na++] = lk_assign (m, "delay",			2, EMAC_DOUBLE,   1, 0, 0.0, 0, 0);
	asg [na++] = lk_assign (m, "packet formats",2, EMAC_STRING,   4, "all formatted,unformatted", 0, 0, 0);
	/* the pipeline: transmission delay, propagation delay, no errors */
	asg [na++] = lk_assign (m, "txdel model",	3, EMAC_DATAFILE, 6, "dpt_txdel", 0, 0, 0);
	asg [na++] = lk_assign (m, "propdel model",	3, EMAC_DATAFILE, 6, "dpt_propdel", 0, 0, 0);
	asg [na++] = lk_assign (m, "error model",	3, EMAC_DATAFILE, 6, "error_zero_err", 0, 0, 0);
	asg [na++] = lk_assign (m, "ecc model",		3, EMAC_DATAFILE, 6, "ecc_zero_err", 0, 0, 0);
	asg [na++] = lk_assign (m, "coll model",	3, EMAC_DATAFILE, 6, "NONE", 0, 0, 0);
	asg [na++] = lk_assign (m, "closure model",	3, EMAC_DATAFILE, 6, "NONE", 0, 0, 0);
	asg [na++] = lk_assign (m, "ber",			3, EMAC_DOUBLE,   1, 0, 0.0, 0, 0);
	asg [na++] = lk_assign (m, "channel count",	3, EMAC_INTEGER,  0, 0, 0.0, 1, 0);
	asg [na++] = lk_assign (m, "user id",		3, EMAC_INTEGER,  0, 0, 0.0, 0, 0);
	/* cosmetics, promoted exactly as the installed model leaves them */
	asg [na++] = lk_assign (m, "arrowheads",	2, EMAC_STRING,   8, "head and tail", 0, 0, 0);
	asg [na++] = lk_assign (m, "color",			2, EMAC_COLOR,   10, 0, 0.0, 0, 0);
	asg [na++] = lk_assign (m, "condition",		2, EMAC_TOGGLE,   2, 0, 0.0, 1, 0);
	asg [na++] = lk_assign (m, "cost",			2, EMAC_DOUBLE,   1, 0, 0.0, 0, 0);
	asg [na++] = lk_assign (m, "financial cost",2, EMAC_STRING,   4, "0.00", 0, 0, 0);
	asg [na++] = lk_assign (m, "line style",	2, EMAC_STRING,   8, "solid", 0, 0, 0);
	asg [na++] = lk_assign (m, "symbol",		2, EMAC_STRING,   8, "none", 0, 0, 0);
	asg [na++] = lk_assign (m, "thickness",		2, EMAC_INTEGER,  0, 0, 0.0, 1, 0);

	comments = (Prg_List *) prg_list_create ();
	keywords = (Prg_List *) prg_list_create ();
	for (i = 0; i < na; i++)
		Ema_Model_Attr_Set (m,
			"attribute assignments",	COMP_ARRAY_CONTENTS (i),	asg [i],
			EMAC_EOL);
	Ema_Model_Attr_Set (m,
		"model comments",		COMP_CONTENTS,	comments,
		"keywords",				COMP_CONTENTS,	keywords,
		"simplex link icon",	COMP_CONTENTS,	"PPP_simplex_link",
		"duplex link icon",		COMP_CONTENTS,	"PPP_duplex_link",
		"tooltip",				COMP_CONTENTS,	"netlab point-to-point link",
		"doc file",				COMP_CONTENTS,	"nt_link",
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("NLACmk: link model attrs failed: %s\n", EmaS_Error_Condition);

	if (Ema_Model_Write (m, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: link model write of '%s' failed: %s\n", base, EmaS_Error_Condition);
		return 0;
		}
	printf ("NLACmk: wrote link model '%s'\n", base);
	return 1;
	}


/* ------------------------------------------------------------- the network */

static int
write_network (const char* base, const char* srcm, const char* swm, const char* dstm, const char* lkm,
	double rate, double delay, const char* call_start, const char* interarrival, const char* pksize,
	const char* drpm)
	{
	EmaT_Object_Id	top, topview, net, netview, nd [3], lk;
	static const char*	names [3] = { "src", "sw", "dst" };
	const char*		models [3];
	static const char*	ends [2][4] = {
		{ "src.pt_0", "sw.pt_0", "src.pr_0", "sw.pr_0" },
		{ "sw.pt_1", "dst.pt_0", "sw.pr_1", "dst.pr_0" } };
	static const char*	lnames [2] = { "src_sw", "sw_dst" };
	Prg_List*		extfiles;
	Prg_List*		empty2;
	Prg_List*		empty3;
	int				i;

	models [0] = srcm; models [1] = swm; models [2] = dstm;
	M = Ema_Model_Create (MOD_NETWORK);

	top		= Ema_Object_Create (M, OBJ_NT_SUBNET_FIX);
	topview	= Ema_Object_Create (M, OBJ_NT_SUBNET_VIEW);
	Ema_Object_Attr_Set (M, top,
		"name",			COMP_CONTENTS,				"top",
		"x position",	COMP_CONTENTS,				(double) 0,
		"y position",	COMP_CONTENTS,				(double) 0,
		"x span",		COMP_CONTENTS,				(double) 360,
		"y span",		COMP_CONTENTS,				(double) 180,
		"subnet",		COMP_CONTENTS,				EMAC_NULL_OBJ_ID,
		"view stack",	COMP_ARRAY_CONTENTS (0),	topview,
		"grid unit",	COMP_CONTENTS,				OPC_GRID_UNIT_DEG,
		EMAC_EOL);
	check ("subnet top");

	net		= Ema_Object_Create (M, OBJ_NT_SUBNET_FIX);
	netview	= Ema_Object_Create (M, OBJ_NT_SUBNET_VIEW);
	Ema_Object_Attr_Set (M, net,
		"name",			COMP_CONTENTS,				"net",
		"x position",	COMP_CONTENTS,				(double) 0,
		"y position",	COMP_CONTENTS,				(double) 0,
		"x span",		COMP_CONTENTS,				(double) 0.01,
		"y span",		COMP_CONTENTS,				(double) 0.01,
		"subnet",		COMP_CONTENTS,				top,
		"view stack",	COMP_ARRAY_CONTENTS (0),	netview,
		"grid unit",	COMP_CONTENTS,				OPC_GRID_UNIT_METER,
		EMAC_EOL);
	check ("subnet net");

	for (i = 0; i < 3; i++)
		{
		nd [i] = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);
		Ema_Object_Attr_Set (M, nd [i],
			"name",			COMP_CONTENTS,	names [i],
			"model",		COMP_CONTENTS,	(char *) models [i],
			"x position",	COMP_CONTENTS,	(double) (100 * i),
			"y position",	COMP_CONTENTS,	(double) 0,
			"subnet",		COMP_CONTENTS,	net,
			EMAC_EOL);
		check (names [i]);
		}

	/* The routing-protocol probe (NLAKmk `d`): a node of ours with no transceiver, no stream and
	   no link, whose processor prints at begsim what the ATM models' routing choice reads. */
	if (drpm != 0)
		{
		EmaT_Object_Id	dp = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);

		Ema_Object_Attr_Set (M, dp,
			"name",			COMP_CONTENTS,	"drp",
			"model",		COMP_CONTENTS,	(char *) drpm,
			"x position",	COMP_CONTENTS,	(double) 100,
			"y position",	COMP_CONTENTS,	(double) 100,
			"subnet",		COMP_CONTENTS,	net,
			EMAC_EOL);
		check ("drp");
		}

	/* The source's one application, the case's three values in the model's own defaults.  The
	   node model assigns the symbol "Persistent" to this promoted attribute; the value set here
	   replaces it, as the case's own builder replaces it on this product's side. */
	Ema_Object_Prom_Attr_Set (M, nd [0], "ATM Application Parameters", props_compound ());
	check ("promoting ATM Application Parameters");
	Ema_Object_Attr_Set (M, nd [0],
		"ATM Application Parameters",	COMP_CONTENTS,	app_params (call_start, interarrival, pksize, "constant (1)", "UBR"),
		EMAC_EOL);
	check ("ATM Application Parameters");

	for (i = 0; i < 2; i++)
		{
		lk = Ema_Object_Create (M, OBJ_NT_PTDUP_LINK);
		Ema_Object_Attr_Set (M, lk,
			"name",		COMP_CONTENTS,	lnames [i],
			"model",	COMP_CONTENTS,	(char *) lkm,
			EMAC_EOL);
		Ema_Object_Attr_Set (M, lk, "transmitter a", COMP_CONTENTS, ends [i][0], EMAC_EOL);
		Ema_Object_Attr_Set (M, lk, "transmitter b", COMP_CONTENTS, ends [i][1], EMAC_EOL);
		Ema_Object_Attr_Set (M, lk, "receiver a", COMP_CONTENTS, ends [i][2], EMAC_EOL);
		Ema_Object_Attr_Set (M, lk, "receiver b", COMP_CONTENTS, ends [i][3], EMAC_EOL);
		Ema_Object_Attr_Set (M, lk,
			"data rate",		COMP_CONTENTS,				rate,
			"packet formats",	COMP_CONTENTS,				"all formatted,unformatted",
			"delay",			COMP_CONTENTS,				delay,
			"site a",			COMP_CONTENTS,				nd [i],
			"site b",			COMP_CONTENTS,				nd [i + 1],
			"subnet",			COMP_CONTENTS,				net,
			"path",				COMP_ARRAY_CONTENTS (0),	nt_position ((double) (100 * i), 0.0),
			"path",				COMP_ARRAY_CONTENTS (1),	nt_position ((double) (100 * i + 100), 0.0),
			EMAC_EOL);
		check (lnames [i]);
		}

	extfiles = (Prg_List *) prg_list_create ();
	empty2 = (Prg_List *) prg_list_create ();
	empty3 = (Prg_List *) prg_list_create ();
	prg_list_insert (extfiles, (void *) "link_delay", PRGC_LISTPOS_TAIL);
	/* Files only a pruned child declared (case notes, section 4.5): the network carries them so
	   the run links what the unpruned closure links. `extcheck` proves the sets equal. */
	for (i = 0; i < nnet_ext; i++)
		{
		prg_list_insert (extfiles, (void *) net_ext [i], PRGC_LISTPOS_TAIL);
		printf ("NLACmk:   network external file: %s\n", net_ext [i]);
		}
	Ema_Model_Attr_Set (M,
		"ext fileset",		COMP_CONTENTS,	extfiles,
		"keywords list",	COMP_CONTENTS,	empty2,
		"view subnet",		COMP_CONTENTS,	net,
		"view index list",	COMP_CONTENTS,	empty3,
		EMAC_EOL);
	check ("network model attributes");
	if (errors)
		{
		printf ("NLACmk: network '%s': %d error(s) - NOT written\n", base, errors);
		return 0;
		}
	if (Ema_Model_Write (M, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: network write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("NLACmk: wrote network '%s': src %s, sw %s, dst %s, links %s at %.17g bit/s and %.17g s\n",
		base, srcm, swm, dstm, lkm, rate, delay);
	return 1;
	}

/* ------------------------------------------------------------- the network of atm-cbr-ubr-priority */

/* NLAC2 (2026-12-25): two sources into one switch port. Nodes ubr, cbr, sw, dst in that order,
   which is the order sim/modules/validate/src/case_atm_cbr_ubr.cpp creates them in; duplex links
   ubr_sw (ubr.pt_0 - sw.pt_0) and cbr_sw (cbr.pt_0 - sw.pt_2) at the access rate, sw_dst
   (sw.pt_1 - dst.pt_0) at the trunk rate, all three with one delay. Each source's one application
   is the model's default but for the five arguments of app_params: the UBR source asks for a UBR
   call, the CBR source for a CBR call, both to the destination by name resolution. */
static int
write_network2 (const char* base, const char* srcm, const char* swm, const char* dstm, const char* lkm,
	double access_rate, double trunk_rate, double delay, const char* interarrival, const char* transmission,
	const char* ubr_start, const char* ubr_size, const char* cbr_start, const char* cbr_size, const char* drpm)
	{
	EmaT_Object_Id	top, topview, net, netview, nd [4], lk;
	static const char*	names [4] = { "ubr", "cbr", "sw", "dst" };
	const char*		models [4];
	static const char*	ends [3][4] = {
		{ "ubr.pt_0", "sw.pt_0", "ubr.pr_0", "sw.pr_0" },
		{ "sw.pt_1", "dst.pt_0", "sw.pr_1", "dst.pr_0" },
		{ "cbr.pt_0", "sw.pt_2", "cbr.pr_0", "sw.pr_2" } };
	static const char*	lnames [3] = { "ubr_sw", "sw_dst", "cbr_sw" };
	static const int	site [3][2] = { { 0, 2 }, { 2, 3 }, { 1, 2 } };
	static const double	xy [4][2] = { { 0, 0 }, { 0, 100 }, { 100, 50 }, { 200, 50 } };
	double			rates [3];
	Prg_List*		extfiles;
	Prg_List*		empty2;
	Prg_List*		empty3;
	int				i;

	models [0] = srcm; models [1] = srcm; models [2] = swm; models [3] = dstm;
	rates [0] = access_rate; rates [1] = trunk_rate; rates [2] = access_rate;
	M = Ema_Model_Create (MOD_NETWORK);

	top		= Ema_Object_Create (M, OBJ_NT_SUBNET_FIX);
	topview	= Ema_Object_Create (M, OBJ_NT_SUBNET_VIEW);
	Ema_Object_Attr_Set (M, top,
		"name",			COMP_CONTENTS,				"top",
		"x position",	COMP_CONTENTS,				(double) 0,
		"y position",	COMP_CONTENTS,				(double) 0,
		"x span",		COMP_CONTENTS,				(double) 360,
		"y span",		COMP_CONTENTS,				(double) 180,
		"subnet",		COMP_CONTENTS,				EMAC_NULL_OBJ_ID,
		"view stack",	COMP_ARRAY_CONTENTS (0),	topview,
		"grid unit",	COMP_CONTENTS,				OPC_GRID_UNIT_DEG,
		EMAC_EOL);
	check ("subnet top");

	net		= Ema_Object_Create (M, OBJ_NT_SUBNET_FIX);
	netview	= Ema_Object_Create (M, OBJ_NT_SUBNET_VIEW);
	Ema_Object_Attr_Set (M, net,
		"name",			COMP_CONTENTS,				"net",
		"x position",	COMP_CONTENTS,				(double) 0,
		"y position",	COMP_CONTENTS,				(double) 0,
		"x span",		COMP_CONTENTS,				(double) 0.01,
		"y span",		COMP_CONTENTS,				(double) 0.01,
		"subnet",		COMP_CONTENTS,				top,
		"view stack",	COMP_ARRAY_CONTENTS (0),	netview,
		"grid unit",	COMP_CONTENTS,				OPC_GRID_UNIT_METER,
		EMAC_EOL);
	check ("subnet net");

	for (i = 0; i < 4; i++)
		{
		nd [i] = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);
		Ema_Object_Attr_Set (M, nd [i],
			"name",			COMP_CONTENTS,	names [i],
			"model",		COMP_CONTENTS,	(char *) models [i],
			"x position",	COMP_CONTENTS,	xy [i][0],
			"y position",	COMP_CONTENTS,	xy [i][1],
			"subnet",		COMP_CONTENTS,	net,
			EMAC_EOL);
		check (names [i]);
		}

	/* The routing-protocol probe, as in NLAC1. */
	if (drpm != 0)
		{
		EmaT_Object_Id	dp = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);

		Ema_Object_Attr_Set (M, dp,
			"name",			COMP_CONTENTS,	"drp",
			"model",		COMP_CONTENTS,	(char *) drpm,
			"x position",	COMP_CONTENTS,	(double) 100,
			"y position",	COMP_CONTENTS,	(double) 150,
			"subnet",		COMP_CONTENTS,	net,
			EMAC_EOL);
		check ("drp");
		}

	for (i = 0; i < 2; i++)
		{
		Ema_Object_Prom_Attr_Set (M, nd [i], "ATM Application Parameters", props_compound ());
		check ("promoting ATM Application Parameters");
		Ema_Object_Attr_Set (M, nd [i],
			"ATM Application Parameters",	COMP_CONTENTS,
				i == 0 ? app_params (ubr_start, interarrival, ubr_size, transmission, "UBR")
					   : app_params (cbr_start, interarrival, cbr_size, transmission, "CBR"),
			EMAC_EOL);
		check ("ATM Application Parameters");
		}

	for (i = 0; i < 3; i++)
		{
		lk = Ema_Object_Create (M, OBJ_NT_PTDUP_LINK);
		Ema_Object_Attr_Set (M, lk,
			"name",		COMP_CONTENTS,	lnames [i],
			"model",	COMP_CONTENTS,	(char *) lkm,
			EMAC_EOL);
		Ema_Object_Attr_Set (M, lk, "transmitter a", COMP_CONTENTS, ends [i][0], EMAC_EOL);
		Ema_Object_Attr_Set (M, lk, "transmitter b", COMP_CONTENTS, ends [i][1], EMAC_EOL);
		Ema_Object_Attr_Set (M, lk, "receiver a", COMP_CONTENTS, ends [i][2], EMAC_EOL);
		Ema_Object_Attr_Set (M, lk, "receiver b", COMP_CONTENTS, ends [i][3], EMAC_EOL);
		Ema_Object_Attr_Set (M, lk,
			"data rate",		COMP_CONTENTS,				rates [i],
			"packet formats",	COMP_CONTENTS,				"all formatted,unformatted",
			"delay",			COMP_CONTENTS,				delay,
			"site a",			COMP_CONTENTS,				nd [site [i][0]],
			"site b",			COMP_CONTENTS,				nd [site [i][1]],
			"subnet",			COMP_CONTENTS,				net,
			"path",				COMP_ARRAY_CONTENTS (0),	nt_position (xy [site [i][0]][0], xy [site [i][0]][1]),
			"path",				COMP_ARRAY_CONTENTS (1),	nt_position (xy [site [i][1]][0], xy [site [i][1]][1]),
			EMAC_EOL);
		check (lnames [i]);
		}

	extfiles = (Prg_List *) prg_list_create ();
	empty2 = (Prg_List *) prg_list_create ();
	empty3 = (Prg_List *) prg_list_create ();
	prg_list_insert (extfiles, (void *) "link_delay", PRGC_LISTPOS_TAIL);
	for (i = 0; i < nnet_ext; i++)
		{
		prg_list_insert (extfiles, (void *) net_ext [i], PRGC_LISTPOS_TAIL);
		printf ("NLACmk:   network external file: %s\n", net_ext [i]);
		}
	Ema_Model_Attr_Set (M,
		"ext fileset",		COMP_CONTENTS,	extfiles,
		"keywords list",	COMP_CONTENTS,	empty2,
		"view subnet",		COMP_CONTENTS,	net,
		"view index list",	COMP_CONTENTS,	empty3,
		EMAC_EOL);
	check ("network model attributes");
	if (errors)
		{
		printf ("NLACmk: network '%s': %d error(s) - NOT written\n", base, errors);
		return 0;
		}
	if (Ema_Model_Write (M, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: network write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("NLACmk: wrote network '%s': ubr+cbr %s, sw %s, dst %s, links %s at %.17g and %.17g bit/s and %.17g s\n",
		base, srcm, swm, dstm, lkm, access_rate, trunk_rate, delay);
	return 1;
	}

/* ------------------------------------------------------------- the probe list */

/* Every statistic the case compares, every ATM VC and ATM Switch statistic of every node (K122:
   their dimensions and names are what the capture is for), and the ATM layers' class delays. */
static int
write_probes (const char* base)
	{
	EmaT_Model_Id	pm;
	static const char*	nodes [3] = { "src", "sw", "dst" };
	static const char*	vc [9] = { "Load (bits)", "Load (bits/sec)", "Load (cells)", "Load (cells/sec)",
		"Throughput (bits)", "Throughput (bits/sec)", "Throughput (cells)", "Throughput (cells/sec)", "Utilization" };
	static const char*	sw [12] = { "Allowed Cell Rate (per call)(Mbps)", "Buffer Usage (bytes)",
		"Buffer Usage (packets)", "Cell Latency (secs)", "Queue Delay Deviation (sec)", "Queuing Delay (sec)",
		"Traffic Dropped (bits/sec)", "Traffic Dropped (packets/sec)", "Traffic Received (bits/sec)",
		"Traffic Received (packets/sec)", "Traffic Sent (bits/sec)", "Traffic Sent (packets/sec)" };
	char			nm [64];
	int				n, k;

	pm = Ema_Model_Create (MOD_PROBES);
	Ema_Model_Attr_Set (pm, "network name", COMP_CONTENTS, (char *) base, EMAC_EOL);
	check ("probe list network name");

	/* the call */
	sprobe (pm, "setup",    "net", "src", "ATM_call_control", "ATM", "Call Setup Time (sec)");
	sprobe (pm, "blocking", "net", "src", "ATM_call_control", "ATM", "Call Blocking Ratio (%)");
	/* the traffic, both ends */
	sprobe (pm, "load_bits",  "net", "src", "traf_src",  "ATM", "Load (bits)");
	sprobe (pm, "load_pkts",  "net", "src", "traf_src",  "ATM", "Load (pkts)");
	sprobe (pm, "thru_bits",  "net", "dst", "traf_sink", "ATM", "Throughput (bits)");
	sprobe (pm, "thru_pkts",  "net", "dst", "traf_sink", "ATM", "Throughput (pkts)");
	/* the delays */
	sprobe (pm, "aal5_delay", "net", "dst", "AAL",       "ATM", "AAL5 Delay (sec)");
	sprobe (pm, "ubr_delay",  "net", "dst", "ATM_layer", "ATM", "UBR Cell Delay (sec)");
	sprobe (pm, "cell_delay", "net", "dst", "ATM_layer", "ATM", "Cell Delay (sec)");
	/* finding K122: the dimensioned statistics, every node */
	for (n = 0; n < 3; n++)
		{
		for (k = 0; k < 9; k++)
			{
			sprintf (nm, "%s_vc%d", nodes [n], k);
			sprobe (pm, nm, "net", nodes [n], "ATM_layer", "ATM VC", vc [k]);
			}
		for (k = 0; k < 12; k++)
			{
			sprintf (nm, "%s_sw%d", nodes [n], k);
			sprobe (pm, nm, "net", nodes [n], "ATM_switch", "ATM Switch", sw [k]);
			}
		}
	if (errors)
		{
		printf ("NLACmk: probe list: %d error(s) - NOT written\n", errors);
		return 0;
		}
	if (Ema_Model_Write (pm, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: probe write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("NLACmk: wrote probe list '%s' (%d probes)\n", base, pb_y / 40);
	return 1;
	}

/* NLAC2's probe list: per source the call and the load, at the destination the traffic, the AAL5
   delay and the three class delays, the per-application packet delay (the generator registers
   "ATM.Delay (secs) -->" and the sink writes it through the packet's handle, so it is recorded
   under the source: ams_traf_gen_v3.pr.c:1119, :1173-1176), and every ATM VC and ATM Switch
   statistic of every node, so that the header shows the names the reference gives them. */
static int
write_probes2 (const char* base)
	{
	EmaT_Model_Id	pm;
	static const char*	nodes [4] = { "ubr", "cbr", "sw", "dst" };
	static const char*	vc [9] = { "Load (bits)", "Load (bits/sec)", "Load (cells)", "Load (cells/sec)",
		"Throughput (bits)", "Throughput (bits/sec)", "Throughput (cells)", "Throughput (cells/sec)", "Utilization" };
	static const char*	sw [12] = { "Allowed Cell Rate (per call)(Mbps)", "Buffer Usage (bytes)",
		"Buffer Usage (packets)", "Cell Latency (secs)", "Queue Delay Deviation (sec)", "Queuing Delay (sec)",
		"Traffic Dropped (bits/sec)", "Traffic Dropped (packets/sec)", "Traffic Received (bits/sec)",
		"Traffic Received (packets/sec)", "Traffic Sent (bits/sec)", "Traffic Sent (packets/sec)" };
	char			nm [64];
	int				n, k;

	pm = Ema_Model_Create (MOD_PROBES);
	Ema_Model_Attr_Set (pm, "network name", COMP_CONTENTS, (char *) base, EMAC_EOL);
	check ("probe list network name");

	for (n = 0; n < 2; n++)
		{
		sprintf (nm, "%s_setup", nodes [n]);
		sprobe (pm, nm, "net", nodes [n], "ATM_call_control", "ATM", "Call Setup Time (sec)");
		sprintf (nm, "%s_blocking", nodes [n]);
		sprobe (pm, nm, "net", nodes [n], "ATM_call_control", "ATM", "Call Blocking Ratio (%)");
		sprintf (nm, "%s_load_bits", nodes [n]);
		sprobe (pm, nm, "net", nodes [n], "traf_src", "ATM", "Load (bits)");
		sprintf (nm, "%s_load_pkts", nodes [n]);
		sprobe (pm, nm, "net", nodes [n], "traf_src", "ATM", "Load (pkts)");
		sprintf (nm, "%s_pkt_delay", nodes [n]);
		sprobe (pm, nm, "net", nodes [n], "traf_src", "ATM", "Delay (secs) -->");
		}
	sprobe (pm, "thru_bits",  "net", "dst", "traf_sink", "ATM", "Throughput (bits)");
	sprobe (pm, "thru_pkts",  "net", "dst", "traf_sink", "ATM", "Throughput (pkts)");
	sprobe (pm, "aal5_delay", "net", "dst", "AAL",       "ATM", "AAL5 Delay (sec)");
	sprobe (pm, "cbr_delay",  "net", "dst", "ATM_layer", "ATM", "CBR Cell Delay (sec)");
	sprobe (pm, "ubr_delay",  "net", "dst", "ATM_layer", "ATM", "UBR Cell Delay (sec)");
	sprobe (pm, "cell_delay", "net", "dst", "ATM_layer", "ATM", "Cell Delay (sec)");
	for (n = 0; n < 4; n++)
		{
		for (k = 0; k < 9; k++)
			{
			sprintf (nm, "%s_vc%d", nodes [n], k);
			sprobe (pm, nm, "net", nodes [n], "ATM_layer", "ATM VC", vc [k]);
			}
		for (k = 0; k < 12; k++)
			{
			sprintf (nm, "%s_sw%d", nodes [n], k);
			sprobe (pm, nm, "net", nodes [n], "ATM_switch", "ATM Switch", sw [k]);
			}
		}
	if (errors)
		{
		printf ("NLACmk: probe list: %d error(s) - NOT written\n", errors);
		return 0;
		}
	if (Ema_Model_Write (pm, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: probe write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("NLACmk: wrote probe list '%s' (%d probes)\n", base, pb_y / 40);
	return 1;
	}

static int
prefixed (const char* s)
	{
	return strncmp (s, "NLAC", 4) == 0;
	}

/* ------------------------------------------------------------- extcheck */

/* Adds every string of `l` to `set` (n entries, at most cap), without duplicates. */
static void
set_add_list (Prg_List* l, const char** set, int* n, int cap)
	{
	int	i, k, sz = l ? prg_list_size (l) : 0;

	for (i = 0; i < sz; i++)
		{
		const char*	s = (const char *) prg_list_access (l, i);

		for (k = 0; k < *n; k++)
			if (strcmp (set [k], s) == 0)
				break;
		if (k == *n && *n < cap)
			set [(*n)++] = s;
		}
	}

static int
set_has (const char** set, int n, const char* s)
	{
	int	k;

	for (k = 0; k < n; k++)
		if (strcmp (set [k], s) == 0)
			return 1;
	return 0;
	}

/* extcheck <network> <copy> ... -- <required> ... -- <network's own> ...
   After a prune the link must still hold what the unpruned closure held. <required> is what the
   pruned models declare (ext_sets.py `required`, as the copies name them); <network's own> is what
   the network declares with no prune (link_delay). Each copy and the network are READ BACK as
   written; U is the union of the copies' lists, N the network's. The unpruned set is
   U + <required> + <network's own>, so it passes when every required and own file is in U or N,
   and N holds nothing outside the unpruned set: then U + N equals it. Anything else is
   EXTCHECK FAIL, exit 1. */
static int
ext_check (int argc, char* argv [])
	{
	static const char*	u [512];
	static const char*	nn [64];
	int					nu = 0, nnn = 0, i, sep = -1, sep2 = -1, bad = 0;
	EmaT_Model_Id		m;
	Prg_List*			l;

	for (i = 3; i < argc; i++)
		if (strcmp (argv [i], "--") == 0)
			{
			if (sep < 0)
				sep = i;
			else if (sep2 < 0)
				sep2 = i;
			}
	if (sep < 0 || sep2 < 0 || sep2 == argc - 1)
		{
		printf ("NLACmk: extcheck <network> <copy> ... -- <required> ... -- <network's own> ...\nEXTCHECK FAIL\n");
		return 1;
		}
	for (i = 3; i < sep; i++)
		{
		m = Ema_Model_Read (MOD_PROCESS, argv [i]);
		if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
			{
			printf ("NLACmk: extcheck: cannot read '%s': %s\nEXTCHECK FAIL\n", argv [i], EmaS_Error_Condition);
			return 1;
			}
		l = 0;
		Ema_Model_Attr_Get (m, "ext fileset", COMP_CONTENTS, &l, EMAC_EOL);
		set_add_list (l, u, &nu, 512);
		}
	m = Ema_Model_Read (MOD_NETWORK, argv [2]);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLACmk: extcheck: cannot read network '%s': %s\nEXTCHECK FAIL\n", argv [2], EmaS_Error_Condition);
		return 1;
		}
	l = 0;
	Ema_Model_Attr_Get (m, "ext fileset", COMP_CONTENTS, &l, EMAC_EOL);
	set_add_list (l, nn, &nnn, 64);
	printf ("NLACmk: extcheck: %d copies, %d files in their lists, %d in the network's\n", sep - 3, nu, nnn);
	for (i = sep + 1; i < argc; i++)
		if (i != sep2 && !set_has (u, nu, argv [i]) && !set_has (nn, nnn, argv [i]))
			{
			printf ("NLACmk: extcheck: MISSING %s (%s; nothing linked declares it)\n", argv [i],
				i < sep2 ? "a pruned model declares it" : "the unpruned network declares it");
			bad++;
			}
	for (i = 0; i < nnn; i++)
		{
		int	k, req = 0;

		for (k = sep + 1; k < argc; k++)
			if (k != sep2 && strcmp (argv [k], nn [i]) == 0)
				req = 1;
		if (!req && !set_has (u, nu, nn [i]))
			{
			printf ("NLACmk: extcheck: EXTRA %s (the network adds a file the unpruned closure does not have)\n", nn [i]);
			bad++;
			}
		}
	printf (bad ? "EXTCHECK FAIL (%d)\n" : "EXTCHECK PASS (%d)\n", bad);
	return bad ? 1 : 0;
	}

/* The optional tail of `net` and `net2`: an NLAK probe node, and ext=<NLAC file> ... */
static int
net_tail (int argc, char* argv[], int first, const char** drpm)
	{
	int	i;

	for (i = first; i < argc; i++)
		{
		if (strncmp (argv [i], "ext=", 4) == 0)
			{
			if (!prefixed (argv [i] + 4) || nnet_ext >= 8)
				{
				printf ("NLACmk: network external file '%s' refused (not NLAC, or more than 8)\n", argv [i] + 4);
				return 0;
				}
			net_ext [nnet_ext++] = argv [i] + 4;
			}
		else if (*drpm == 0 && strncmp (argv [i], "NLAK", 4) == 0)
			*drpm = argv [i];
		else
			{
			printf ("NLACmk: net argument '%s' is neither an NLAK probe node nor ext=<NLAC file> - refused\n", argv [i]);
			return 0;
			}
		}
	for (i = 3; i <= 6; i++)
		if (!prefixed (argv [i]))
			{
			printf ("NLACmk: model '%s' does not start NLAC - refused\n", argv [i]);
			return 0;
			}
	return 1;
	}

int main (int argc, char* argv[])
	{
	static struct Rename	r [64];
	static char				buf [64][512];
	int						nr = 0, i, want, ok = 0;

	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);
	if (argc < 3)
		{
		printf ("usage: see the header of NLACmk.em.c\n");
		return 1;
		}
	if (strcmp (argv [1], "extcheck") == 0)
		return ext_check (argc, argv);
	if (strcmp (argv [1], "link") == 0 || strcmp (argv [1], "probe") == 0 || strcmp (argv [1], "net") == 0 ||
		strcmp (argv [1], "net2") == 0 || strcmp (argv [1], "probe2") == 0)
		{
		if (!prefixed (argv [2]))
			{
			printf ("NLACmk: output name '%s' does not start NLAC - refused\n", argv [2]);
			return 1;
			}
		if (strcmp (argv [1], "link") == 0)
			ok = write_link_model (argv [2]);
		else if (strcmp (argv [1], "probe") == 0)
			ok = write_probes (argv [2]);
		else if (strcmp (argv [1], "probe2") == 0)
			ok = write_probes2 (argv [2]);
		else if (strcmp (argv [1], "net2") == 0)
			{
			const char*	drpm = 0;

			if (argc < 16)
				{
				printf ("NLACmk: net2 <out> <src> <sw> <dst> <link> <access rate> <trunk rate> <delay> <interarrival> <transmission> <ubr start> <ubr size> <cbr start> <cbr size> [<probe node>] [ext=<file> ...]\n");
				return 1;
				}
			if (!net_tail (argc, argv, 16, &drpm))
				return 1;
			ok = write_network2 (argv [2], argv [3], argv [4], argv [5], argv [6], atof (argv [7]), atof (argv [8]),
				atof (argv [9]), argv [10], argv [11], argv [12], argv [13], argv [14], argv [15], drpm);
			}
		else
			{
			const char*	drpm = 0;

			if (argc < 12)
				{
				printf ("NLACmk: net <out> <src> <sw> <dst> <link> <rate> <delay> <call start> <interarrival> <size> [<probe node>] [ext=<file> ...]\n");
				return 1;
				}
			for (i = 12; i < argc; i++)
				{
				if (strncmp (argv [i], "ext=", 4) == 0)
					{
					if (!prefixed (argv [i] + 4) || nnet_ext >= 8)
						{
						printf ("NLACmk: network external file '%s' refused (not NLAC, or more than 8)\n", argv [i] + 4);
						return 1;
						}
					net_ext [nnet_ext++] = argv [i] + 4;
					}
				else if (drpm == 0 && strncmp (argv [i], "NLAK", 4) == 0)
					drpm = argv [i];
				else
					{
					printf ("NLACmk: net argument '%s' is neither an NLAK probe node nor ext=<NLAC file> - refused\n", argv [i]);
					return 1;
					}
				}
			for (i = 3; i <= 6; i++)
				if (!prefixed (argv [i]))
					{
					printf ("NLACmk: model '%s' does not start NLAC - refused\n", argv [i]);
					return 1;
					}
			ok = write_network (argv [2], argv [3], argv [4], argv [5], argv [6], atof (argv [7]), atof (argv [8]),
				argv [9], argv [10], argv [11], drpm);
			}
		}
	else
		{
		if (argc < 5)
			{
			printf ("usage: NLACmk.em.x proc|node <in> <out> <want> [from=to ...]\n");
			return 1;
			}
		if (!prefixed (argv [3]))
			{
			printf ("NLACmk: output name '%s' does not start NLAC - refused\n", argv [3]);
			return 1;
			}
		want = atoi (argv [4]);
		for (i = 5; i < argc && nr < 64; i++)
			{
			char*	eq;

			if (strncmp (argv [i], "drop=", 5) == 0 && strcmp (argv [1], "proc") == 0 && ndrops < 8)
				{
				drops [ndrops++] = argv [i] + 5;
				continue;
				}
			strncpy (buf [nr], argv [i], 511);
			eq = strchr (buf [nr], '=');
			if (eq == 0 || !prefixed (eq + 1))
				{
				printf ("NLACmk: '%s' is not from=NLAC... - refused\n", argv [i]);
				return 1;
				}
			*eq = '\0';
			r [nr].from = buf [nr];
			r [nr].to = eq + 1;
			nr++;
			}
		if (strcmp (argv [1], "proc") == 0)			ok = copy_process (argv [2], argv [3], r, nr, want, 0);
		else if (strcmp (argv [1], "node") == 0)	ok = copy_node (argv [2], argv [3], r, nr, want);
		else
			{
			printf ("NLACmk: unknown mode '%s'\n", argv [1]);
			return 1;
			}
		}
	printf ("NLACmk: %s, %d error(s)\n", ok ? "DONE" : "NOTHING WRITTEN", errors);
	return ok ? 0 : 2;
	}
