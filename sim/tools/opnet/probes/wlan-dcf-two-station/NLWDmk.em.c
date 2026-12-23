/* NLWDmk.em.c - reference-side scenario builder for the netlab validation case
 * `wlan-dcf-two-station`.
 *
 * PROVENANCE: ours (2026-12-23), written against the reference simulator's External Model Access
 * API; the helper functions between the two marked lines are NLSWgen.em.c's, unchanged apart
 * from the program name in their messages.
 *
 * WHY EVERYTHING IS A PRIVATE COPY.  No WLAN simulation had ever been run in this VM: on
 * 2026-12-23 the installation held no compiled object for the four WLAN process models, for
 * wlan_support.ex.c or for any of the nine wlan_* pipeline stages (listing
 * refroot/wlan-dcf-two-station/inst_objects_listing_2.txt).  A run that names them compiles them
 * INTO the installation.  So this program writes, into the model directory only:
 *
 *   NLWDdisp.pr.m   = wlan_dispatch, its child-process list, its external-file list and its two
 *                     op_pro_create() names pointed at the copies below
 *   NLWDmac.pr.m    = wlan_mac,           external file wlan_support -> NLWDsup
 *   NLWDhcf.pr.m    = wlan_mac_hcf,       the same
 *   NLWDintf.pr.m   = wlan_mac_interface, renamed only
 *   NLWDsink.pr.m   = sink with the ambiguous transition out of DISCARD removed (as NLSWsink)
 *   NLWDsta.nd.m    = wlan_station_adv with its three modules pointed at the copies and its nine
 *                     wlan_* pipeline stages pointed at NLWD<stage> (sources copied beside it by
 *                     the driver, with the entry point renamed and nothing else)
 *   <base>.nt.m     two NLWDsta nodes `a` and `b`, <distance> metres apart in a metre-grid subnet
 *   <base>.pb.m     the probe list
 *
 * usage: NLWDmk.em.x <base> <distance m> <interarrival s> <payload bits> <first start s>
 *
 * Every Wireless LAN parameter is LEFT AT THE MODEL'S DEFAULT (Direct Sequence, 11 Mbps, channel
 * auto assigned, 0.005 W, -95 dBm, no RTS, no fragmentation, 256000-bit buffer, no access point).
 * `a` sends to `b`; `b`'s generator is left at its default, which never starts.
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
static int				errors = 0;

static void
check (const char* what)
	{
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLWDmk: %s FAILED: %s\n", what, EmaS_Error_Condition);
		errors++;
		}
	}

/* ===== begin: helpers of NLSWgen.em.c ===== */
/* ---------------------------------------------------------------- properties */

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

/* -------------------------------------------------------- traffic parameters */

/* The compound value for bursty_source's "Traffic Generation Parameters": one
 * row with Start Time / ON State Time / OFF State Time and a nested "Packet
 * Generation Arguments" row with Interarrival Time / Packet Size.  All four
 * leaves are distribution specification strings, so a CONSTANT process is set
 * rather than hoped for (the station model's own documentation describes the
 * generator as exponential). */
static EmaT_Object_Id
traffic_params (const char* start, const char* on, const char* off,
	const char* interarrival, const char* pksize)
	{
	EmaT_Object_Id	outer_val, outer_obj, inner_val, inner_obj;

	inner_val = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	inner_obj = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, inner_obj, "Interarrival Time", props_string ());
	Ema_Object_Prom_Attr_Set (M, inner_obj, "Packet Size", props_string ());
	Ema_Object_Attr_Set (M, inner_obj,
		"Interarrival Time",	COMP_PROMOTE,	EMAC_DISABLED,
		"Interarrival Time",	COMP_CONTENTS,	interarrival,
		"Packet Size",			COMP_PROMOTE,	EMAC_DISABLED,
		"Packet Size",			COMP_CONTENTS,	pksize,
		EMAC_EOL);
	Ema_Object_Attr_Set (M, inner_val,
		"count",	COMP_CONTENTS,				1,
		"list",		COMP_ARRAY_CONTENTS (0),	inner_obj,
		EMAC_EOL);

	outer_val = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	outer_obj = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);
	Ema_Object_Prom_Attr_Set (M, outer_obj, "Start Time", props_string ());
	Ema_Object_Prom_Attr_Set (M, outer_obj, "ON State Time", props_string ());
	Ema_Object_Prom_Attr_Set (M, outer_obj, "OFF State Time", props_string ());
	Ema_Object_Prom_Attr_Set (M, outer_obj, "Packet Generation Arguments", props_compound ());
	Ema_Object_Attr_Set (M, outer_obj,
		"Start Time",					COMP_PROMOTE,	EMAC_DISABLED,
		"Start Time",					COMP_CONTENTS,	start,
		"ON State Time",				COMP_PROMOTE,	EMAC_DISABLED,
		"ON State Time",				COMP_CONTENTS,	on,
		"OFF State Time",				COMP_PROMOTE,	EMAC_DISABLED,
		"OFF State Time",				COMP_CONTENTS,	off,
		"Packet Generation Arguments",	COMP_PROMOTE,	EMAC_DISABLED,
		"Packet Generation Arguments",	COMP_CONTENTS,	inner_val,
		EMAC_EOL);
	Ema_Object_Attr_Set (M, outer_val,
		"count",	COMP_CONTENTS,				1,
		"list",		COMP_ARRAY_CONTENTS (0),	outer_obj,
		EMAC_EOL);

	return outer_val;
	}

/* ---------------------------------------------------------------- probe list */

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
		printf ("NLWDmk: sprobe '%s' failed: %s\n", name, EmaS_Error_Condition);
	}

static void
gsprobe (EmaT_Model_Id pm, const char* name, const char* group, const char* stat)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (pm, OBJ_PB_GSPROBE);
	Ema_Object_Attr_Set (pm, o,
		"name",			COMP_CONTENTS,	name,
		"group",		COMP_CONTENTS,	group,
		"statistic",	COMP_CONTENTS,	stat,
		"vector data",	COMP_TOGGLE,	EMAC_ENABLED,
		"capture mode",	COMP_CONTENTS,	"normal",
		"scalar data",	COMP_TOGGLE,	EMAC_DISABLED,
		"draw style",	COMP_CONTENTS,	"linear",
		"pos",			COMP_CONTENTS,	pb_position (pm, 50.0, (double) (pb_y += 40)),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("NLWDmk: gsprobe '%s' failed: %s\n", name, EmaS_Error_Condition);
	}

/* ===== end: helpers of NLSWgen.em.c ===== */

/* ------------------------------------------------------------ process copies */

struct Rename { const char* from; const char* to; };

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
			printf ("NLWDmk:   %s: '%s' -> '%s'\n", what, s, t);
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
				printf ("NLWDmk:   %s line %d: %s -> \"%s\"\n", what, i, quoted, r [k].to);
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
		printf ("NLWDmk: cannot read process model '%s': %s\n", in, EmaS_Error_Condition);
		return 0;
		}
	printf ("NLWDmk: read process model '%s'\n", in);

	l = 0;
	Ema_Model_Attr_Get (m, "child processes", COMP_CONTENTS, &l, EMAC_EOL);
	check ("reading child processes");
	printf ("NLWDmk:   child processes: %d\n", l ? prg_list_size (l) : -1);
	Ema_Model_Attr_Set (m, "child processes", COMP_CONTENTS,
		list_renamed (l, r, nr, "child process", &changed), EMAC_EOL);
	check ("writing child processes");

	l = 0;
	Ema_Model_Attr_Get (m, "ext fileset", COMP_CONTENTS, &l, EMAC_EOL);
	check ("reading ext fileset");
	n = l ? prg_list_size (l) : -1;
	printf ("NLWDmk:   external files: %d:", n);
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
	printf ("NLWDmk:   states: %d\n", n);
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
		printf ("NLWDmk:   removed %d ambiguous transition(s) out of DISCARD\n", killed);
		if (killed != 1)
			{
			printf ("NLWDmk: expected exactly one\n");
			errors++;
			}
		}

	if (changed != want)
		{
		printf ("NLWDmk: '%s': %d rename(s), expected %d - NOT written\n", in, changed, want);
		errors++;
		return 0;
		}
	if (errors)
		return 0;
	if (Ema_Model_Write (m, (char *) out) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLWDmk: write of %s failed: %s\n", out, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLWDmk: wrote %s.pr.m (%d rename(s))\n", out, changed);
	return 1;
	}

/* ------------------------------------------------------------ the node model */

struct Stage { const char* attr; const char* from; const char* to; };

static int
set_stages (EmaT_Model_Id m, EmaT_Object_Type type, const char* kind, const struct Stage* s)
	{
	int		n = 0, i, k, done = 0;
	char	cur [256];

	Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (type), &n, EMAC_EOL);
	printf ("NLWDmk:   %d %s object(s)\n", n, kind);
	for (i = 0; i < n; i++)
		{
		EmaT_Object_Id	o = Ema_Object_Nth (m, type, i);

		for (k = 0; s [k].attr != 0; k++)
			{
			cur [0] = '\0';
			Ema_Object_Attr_Get (m, o, (char *) s [k].attr, COMP_CONTENTS, cur, EMAC_EOL);
			check (s [k].attr);
			if (strcmp (cur, s [k].from) != 0)
				{
				printf ("NLWDmk:   %s '%s' is '%s', expected '%s'\n", kind, s [k].attr, cur, s [k].from);
				errors++;
				continue;
				}
			Ema_Object_Attr_Set (m, o, (char *) s [k].attr, COMP_CONTENTS, (char *) s [k].to, EMAC_EOL);
			check (s [k].attr);
			cur [0] = '\0';
			Ema_Object_Attr_Get (m, o, (char *) s [k].attr, COMP_CONTENTS, cur, EMAC_EOL);
			printf ("NLWDmk:   %s '%s': %s -> %s\n", kind, s [k].attr, s [k].from, cur);
			if (strcmp (cur, s [k].to) == 0)
				done++;
			}
		}
	return done;
	}

/* Prints every stage attribute of the radio objects, so that the three generic stages left
   alone are on record too. */
static void
print_stages (EmaT_Model_Id m, EmaT_Object_Type type, const char* kind, const char** attrs)
	{
	int		n = 0, i, k;
	char	cur [256];

	Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (type), &n, EMAC_EOL);
	for (i = 0; i < n; i++)
		for (k = 0; attrs [k] != 0; k++)
			{
			cur [0] = '\0';
			EmaS_Oper_Status = EMAC_COMPCODE_SUCCESS;
			Ema_Object_Attr_Get (m, Ema_Object_Nth (m, type, i), (char *) attrs [k], COMP_CONTENTS, cur, EMAC_EOL);
			printf ("NLWDmk:   final %s '%s' = '%s'%s\n", kind, attrs [k], cur,
				EmaS_Oper_Status == EMAC_COMPCODE_FAILURE ? " (read failed)" : "");
			}
	}

static int
write_station_node (void)
	{
	EmaT_Model_Id	m;
	char			name [256], pm [256];
	int				n, i, k, mods = 0, st;
	static const struct Rename	modules [] = {
		{ "wireless_lan_mac",	"NLWDdisp" },
		{ "wlan_mac_intf",		"NLWDintf" },
		{ "sink",				"NLWDsink" } };
	static const struct Stage	tx [] = {
		{ "rxgroup model",		"wlan_rxgroup",		"NLWDrxgroup" },
		{ "txdel model",		"wlan_txdel",		"NLWDtxdel" },
		{ "chanmatch model",	"wlan_chanmatch",	"NLWDchanmatch" },
		{ "propdel model",		"wlan_propdel",		"NLWDpropdel" },
		{ 0, 0, 0 } };
	static const struct Stage	rx [] = {
		{ "power model",		"wlan_power",		"NLWDpower" },
		{ "inoise model",		"wlan_inoise",		"NLWDinoise" },
		{ "ber model",			"wlan_ber",			"NLWDber" },
		{ "error model",		"wlan_error",		"NLWDerror" },
		{ "ecc model",			"wlan_ecc",			"NLWDecc" },
		{ 0, 0, 0 } };
	static const char*	txall [] = { "rxgroup model", "txdel model", "closure model",
		"chanmatch model", "tagain model", "propdel model", "modulation", 0 };
	static const char*	rxall [] = { "ragain model", "power model", "bkgnoise model",
		"inoise model", "snr model", "ber model", "error model", "ecc model", "modulation", 0 };

	m = Ema_Model_Read (MOD_NODE, "wlan_station_adv");
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLWDmk: cannot read node model 'wlan_station_adv': %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("NLWDmk: read node model 'wlan_station_adv'\n");

	Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (OBJ_ND_PROCESSOR), &n, EMAC_EOL);
	for (i = 0; i < n; i++)
		{
		EmaT_Object_Id	mod = Ema_Object_Nth (m, OBJ_ND_PROCESSOR, i);

		name [0] = pm [0] = '\0';
		Ema_Object_Attr_Get (m, mod, "name", COMP_CONTENTS, name, EMAC_EOL);
		Ema_Object_Attr_Get (m, mod, "process model", COMP_CONTENTS, pm, EMAC_EOL);
		printf ("NLWDmk:   processor '%s' runs '%s'\n", name, pm);
		for (k = 0; k < 3; k++)
			if (strcmp (name, modules [k].from) == 0)
				{
				/* A module whose process model is replaced through EMA loses its begsim
				   interrupt unless it is set again (met on the token-ring probe). */
				Ema_Object_Attr_Set (m, mod, "process model", COMP_CONTENTS, (char *) modules [k].to, EMAC_EOL);
				check ("process model");
				Ema_Object_Attr_Set (m, mod, "begsim intrpt", COMP_TOGGLE, EMAC_ENABLED, EMAC_EOL);
				check ("begsim intrpt");
				pm [0] = '\0';
				Ema_Object_Attr_Get (m, mod, "process model", COMP_CONTENTS, pm, EMAC_EOL);
				printf ("NLWDmk:   processor '%s' now runs '%s'\n", name, pm);
				if (strcmp (pm, modules [k].to) == 0)
					mods++;
				}
		}
	st  = set_stages (m, OBJ_ND_RA_TX, "transmitter", tx);
	st += set_stages (m, OBJ_ND_RA_RX, "receiver", rx);
	print_stages (m, OBJ_ND_RA_TX, "transmitter", txall);
	print_stages (m, OBJ_ND_RA_RX, "receiver", rxall);
	if (mods != 3 || st != 9 || errors)
		{
		printf ("NLWDmk: node model: %d of 3 modules, %d of 9 stages, %d error(s) - NOT written\n",
			mods, st, errors);
		errors++;
		return 0;
		}
	if (Ema_Model_Write (m, "NLWDsta") == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLWDmk: write of NLWDsta failed: %s\n", EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLWDmk: wrote NLWDsta.nd.m\n");
	return 1;
	}

/* ---------------------------------------------------------------------- main */

/* A probe on a channel of a radio module: module, then "channel [0]" as the submodule. */
static void
chprobe (EmaT_Model_Id pm, const char* name, const char* subnet, const char* node,
	const char* module, const char* group, const char* stat)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (pm, OBJ_PB_SPROBE);
	Ema_Object_Attr_Set (pm, o,
		"name",			COMP_CONTENTS,	name,
		"subnet",		COMP_CONTENTS,	subnet,
		"node",			COMP_CONTENTS,	node,
		"module",		COMP_CONTENTS,	module,
		"submodule",	COMP_CONTENTS,	"channel [0]",
		"group",		COMP_CONTENTS,	group,
		"statistic",	COMP_CONTENTS,	stat,
		"vector data",	COMP_TOGGLE,	EMAC_ENABLED,
		"capture mode",	COMP_CONTENTS,	"normal",
		"scalar data",	COMP_TOGGLE,	EMAC_DISABLED,
		"draw style",	COMP_CONTENTS,	"linear",
		"pos",			COMP_CONTENTS,	pb_position (pm, 50.0, (double) (pb_y += 40)),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLWDmk: chprobe '%s' failed: %s\n", name, EmaS_Error_Condition);
		errors++;
		}
	}

int main (int argc, char* argv[])
	{
	EmaT_Model_Id	pm;
	EmaT_Object_Id	top, topview, lan, lanview, node [2];
	const char*		base;
	double			dist, interval, pkbits, pkbytes, start0;
	int				i, s;
	char			nm [64], ia [64], pk [64], st [64];
	static const struct Rename	rdisp [] = {
		{ "wlan_mac_hcf", "NLWDhcf" }, { "wlan_mac", "NLWDmac" }, { "wlan_support", "NLWDsup" } };
	static const struct Rename	rmac [] = { { "wlan_support", "NLWDsup" } };
	static const char*	lstat [] = {
		"Backoff Slots (slots)",
		"Control Traffic Rcvd (bits/sec)", "Control Traffic Rcvd (packets/sec)",
		"Control Traffic Sent (bits/sec)", "Control Traffic Sent (packets/sec)",
		"Data Dropped (Buffer Overflow) (bits/sec)", "Data Dropped (Buffer Overflow) (packets/sec)",
		"Data Dropped (Retry Threshold Exceeded) (bits/sec)",
		"Data Dropped (Retry Threshold Exceeded) (packets/sec)",
		"Data Traffic Rcvd (bits/sec)", "Data Traffic Rcvd (packets/sec)",
		"Data Traffic Sent (bits/sec)", "Data Traffic Sent (packets/sec)",
		"Delay (sec)", "Load (bits/sec)", "Load (packets/sec)", "Media Access Delay (sec)",
		"Queue Size (packets)", "Retransmission Attempts (packets)",
		"Throughput (bits/sec)", "Management Traffic Rcvd (bits/sec)",
		"Management Traffic Rcvd (packets/sec)", "Management Traffic Sent (bits/sec)",
		"Management Traffic Sent (packets/sec)", "AP Connectivity", 0 };
	static const char*	gstat [] = {
		"Data Dropped (Buffer Overflow) (bits/sec)",
		"Data Dropped (Retry Threshold Exceeded) (bits/sec)", "Delay (sec)", "Load (bits/sec)",
		"Media Access Delay (sec)", "Network Load (bits/sec)",
		"Retransmission Attempts (packets)", "Throughput (bits/sec)", 0 };
	static const char*	rxstat [] = {
		"received power (W)", "signal/noise ratio (dB)", "bit error rate", "bit errors per packet",
		"busy", "throughput (bits/sec)", "throughput (packets/sec)", "packet loss ratio",
		"collision status", 0 };
	static const char*	txstat [] = {
		"busy", "throughput (bits/sec)", "throughput (packets/sec)", "utilization", 0 };

	setvbuf (stdout, (char *) 0, _IONBF, 0);
	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);
	if (argc < 6)
		{
		printf ("usage: NLWDmk.em.x <base> <distance m> <interarrival s> <payload bits> <first start s>\n");
		return 1;
		}
	base		= argv [1];
	dist		= atof (argv [2]);
	interval	= atof (argv [3]);
	pkbits		= atof (argv [4]);
	start0		= atof (argv [5]);
	pkbytes		= pkbits / 8.0;
	if (dist < 0.0 || interval <= 0.0 || pkbits <= 0.0 || pkbytes != (double) (long) pkbytes)
		{
		printf ("NLWDmk: bad arguments (the payload must be a positive multiple of 8 bits)\n");
		return 1;
		}

	/* wlan_mac_hcf before wlan_mac in the table: the first is not a prefix match here (the
	   comparison is on the whole quoted name), the order only fixes the log. */
	if (!copy_process ("wlan_dispatch",      "NLWDdisp", rdisp, 3, 5, 0)) return 1;
	if (!copy_process ("wlan_mac",           "NLWDmac",  rmac,  1, 1, 0)) return 1;
	if (!copy_process ("wlan_mac_hcf",       "NLWDhcf",  rmac,  1, 1, 0)) return 1;
	if (!copy_process ("wlan_mac_interface", "NLWDintf", rmac,  1, 0, 0)) return 1;
	if (!copy_process ("sink",               "NLWDsink", rmac,  1, 0, 1)) return 1;
	if (!write_station_node ()) return 1;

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
	check ("top subnet");
	lan		= Ema_Object_Create (M, OBJ_NT_SUBNET_FIX);
	lanview	= Ema_Object_Create (M, OBJ_NT_SUBNET_VIEW);
	Ema_Object_Attr_Set (M, lan,
		"name",			COMP_CONTENTS,				"lan",
		"x position",	COMP_CONTENTS,				(double) 0,
		"y position",	COMP_CONTENTS,				(double) 0,
		"x span",		COMP_CONTENTS,				(double) 0.01,
		"y span",		COMP_CONTENTS,				(double) 0.01,
		"subnet",		COMP_CONTENTS,				top,
		"view stack",	COMP_ARRAY_CONTENTS (0),	lanview,
		"grid unit",	COMP_CONTENTS,				OPC_GRID_UNIT_METER,
		EMAC_EOL);
	check ("lan subnet");

	for (i = 0; i < 2; i++)
		{
		node [i] = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);
		Ema_Object_Attr_Set (M, node [i],
			"name",			COMP_CONTENTS,	i == 0 ? "a" : "b",
			"model",		COMP_CONTENTS,	"NLWDsta",
			"x position",	COMP_CONTENTS,	(double) (i * dist),
			"y position",	COMP_CONTENTS,	(double) 0,
			"subnet",		COMP_CONTENTS,	lan,
			EMAC_EOL);
		check ("node");
		/* Fixed addresses 1 and 2: neither the address nor the destination is drawn.  Each
		   promoted attribute in its own call - a pair that fails in a varargs list takes the
		   rest of the list with it. */
		Ema_Object_Prom_Attr_Set (M, node [i], "Wireless LAN MAC Address", props_int ());
		check ("declaring the MAC address");
		Ema_Object_Attr_Set (M, node [i], "Wireless LAN MAC Address", COMP_CONTENTS, i + 1, EMAC_EOL);
		check ("setting the MAC address");
		Ema_Object_Prom_Attr_Set (M, node [i], "Destination Address", props_int ());
		check ("declaring the destination address");
		Ema_Object_Attr_Set (M, node [i], "Destination Address", COMP_CONTENTS, 2 - i, EMAC_EOL);
		check ("setting the destination address");
		}
	sprintf (st, "constant (%.17g)", start0);
	sprintf (ia, "constant (%.17g)", interval);
	sprintf (pk, "constant (%.17g)", pkbytes);
	Ema_Object_Prom_Attr_Set (M, node [0], "Traffic Generation Parameters", props_compound ());
	check ("declaring the traffic parameters");
	Ema_Object_Attr_Set (M, node [0],
		"Traffic Generation Parameters",	COMP_CONTENTS,
			traffic_params (st, "constant (1e+06)", "constant (0.0)", ia, pk),
		EMAC_EOL);
	check ("setting the traffic parameters");

		{
		Prg_List*	empty1 = (Prg_List *) prg_list_create ();
		Prg_List*	empty2 = (Prg_List *) prg_list_create ();
		Prg_List*	empty3 = (Prg_List *) prg_list_create ();

		Ema_Model_Attr_Set (M,
			"ext fileset",		COMP_CONTENTS,	empty1,
			"keywords list",	COMP_CONTENTS,	empty2,
			"view subnet",		COMP_CONTENTS,	lan,
			"view index list",	COMP_CONTENTS,	empty3,
			EMAC_EOL);
		check ("model attributes");
		}
	if (errors)
		{
		printf ("NLWDmk: %d error(s), network not written\n", errors);
		return 1;
		}
	if (Ema_Model_Write (M, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLWDmk: network write failed: %s\n", EmaS_Error_Condition);
		return 1;
		}
	printf ("NLWDmk: wrote network model '%s'\n", base);

	pm = Ema_Model_Create (MOD_PROBES);
	Ema_Model_Attr_Set (pm, "network name", COMP_CONTENTS, (char *) base, EMAC_EOL);
	check ("probe model attribute");
	for (s = 0; gstat [s] != 0; s++)
		{
		sprintf (nm, "g_%d", s);
		gsprobe (pm, nm, "Wireless LAN", gstat [s]);
		}
	for (i = 0; i < 2; i++)
		{
		const char*	nd = i == 0 ? "a" : "b";

		for (s = 0; lstat [s] != 0; s++)
			{
			sprintf (nm, "%s_l%d", nd, s);
			sprobe (pm, nm, "lan", nd, "wireless_lan_mac", "Wireless Lan", lstat [s]);
			}
		for (s = 0; rxstat [s] != 0; s++)
			{
			sprintf (nm, "%s_rx%d", nd, s);
			chprobe (pm, nm, "lan", nd, "wlan_port_rx0", "radio receiver", rxstat [s]);
			}
		for (s = 0; txstat [s] != 0; s++)
			{
			sprintf (nm, "%s_tx%d", nd, s);
			chprobe (pm, nm, "lan", nd, "wlan_port_tx0", "radio transmitter", txstat [s]);
			}
		}
	if (errors)
		{
		printf ("NLWDmk: %d probe error(s), probe list not written\n", errors);
		return 1;
		}
	if (Ema_Model_Write (pm, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLWDmk: probe write failed: %s\n", EmaS_Error_Condition);
		return 1;
		}
	printf ("NLWDmk: wrote probe list '%s'\n", base);
	printf ("NLWDMK_OK\n");
	return 0;
	}
