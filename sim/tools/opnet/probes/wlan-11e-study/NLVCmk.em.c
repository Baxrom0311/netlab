/* NLVCmk.em.c - private copies of reference models for the netlab validation candidates
 * (sim/docs/validation-candidates.md).  It runs NO simulation and writes only into the model
 * directory, under names the caller gives (the driver refuses any that does not start NLVC).
 *
 * PROVENANCE: ours (2026-12-24), written against the reference simulator's External Model Access
 * API.  The block between the two marked lines is NLWDmk.em.c's (ours, 2026-12-23), unchanged
 * apart from the program name in its messages.
 *
 *   NLVCmk.em.x proc  <in> <out> <want> [from=to ...]   child-process list, external-file list and
 *                                                       op_pro_create() names renamed; nothing else
 *   NLVCmk.em.x node  <in> <out> <want> [from=to ...]   every processor/queue whose `process model`
 *                                                       equals a `from`; begsim toggle kept as read
 *   NLVCmk.em.x net   <in> <out> <want> [from=to ...]   every node/link object whose `model` equals
 *                                                       a `from`
 *   NLVCmk.em.x probe <in> <out> <network name>         the probe list pointed at the copy
 *
 * <want> is the number of renames that must happen; any other count and nothing is written.
 * Every object's name and old and new value is printed, and every model name left untouched is
 * printed too, so the output is the record of what the copy names.
 */
#include <opnet.h>
#include <ema.h>
#include <opnet_emadefs.h>
#include <opnet_constants.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

EMA_EXT_DECS

static int	errors = 0;

static void
check (const char* what)
	{
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLVCmk: %s FAILED: %s\n", what, EmaS_Error_Condition);
		errors++;
		}
	}

/* ===== begin: NLWDmk.em.c, process copies ===== */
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
			printf ("NLVCmk:   %s: '%s' -> '%s'\n", what, s, t);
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
				printf ("NLVCmk:   %s line %d: %s -> \"%s\"\n", what, i, quoted, r [k].to);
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
		printf ("NLVCmk: cannot read process model '%s': %s\n", in, EmaS_Error_Condition);
		return 0;
		}
	printf ("NLVCmk: read process model '%s'\n", in);

	l = 0;
	Ema_Model_Attr_Get (m, "child processes", COMP_CONTENTS, &l, EMAC_EOL);
	check ("reading child processes");
	printf ("NLVCmk:   child processes: %d\n", l ? prg_list_size (l) : -1);
	Ema_Model_Attr_Set (m, "child processes", COMP_CONTENTS,
		list_renamed (l, r, nr, "child process", &changed), EMAC_EOL);
	check ("writing child processes");

	l = 0;
	Ema_Model_Attr_Get (m, "ext fileset", COMP_CONTENTS, &l, EMAC_EOL);
	check ("reading ext fileset");
	n = l ? prg_list_size (l) : -1;
	printf ("NLVCmk:   external files: %d:", n);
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
	printf ("NLVCmk:   states: %d\n", n);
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
		printf ("NLVCmk:   removed %d ambiguous transition(s) out of DISCARD\n", killed);
		if (killed != 1)
			{
			printf ("NLVCmk: expected exactly one\n");
			errors++;
			}
		/* What is left out of DISCARD must be ONE transition, back to DISCARD (the stock
		   behaviour as the oracle README, "Why `nl_sink` exists", states it). */
		{
		int	left = 0, self = 0;

		n = 0;
		Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (OBJ_PR_TRANS), &n, EMAC_EOL);
		for (i = 0; i < n && discard != EMAC_NULL_OBJ_ID; i++)
			{
			char	cond [512], tn [256];

			tr = Ema_Object_Nth (m, OBJ_PR_TRANS, i);
			src = dst = EMAC_NULL_OBJ_ID;
			cond [0] = tn [0] = '\0';
			Ema_Object_Attr_Get (m, tr, "src state", COMP_CONTENTS, &src,
				"dest state", COMP_CONTENTS, &dst, EMAC_EOL);
			if (src != discard)
				continue;
			Ema_Object_Attr_Get (m, tr, "name", COMP_CONTENTS, tn, "condition", COMP_CONTENTS, cond, EMAC_EOL);
			left++;
			if (dst == discard)
				self++;
			printf ("NLVCmk:   left out of DISCARD: '%s' to %s, condition '%s'\n",
				tn, dst == discard ? "DISCARD" : "ANOTHER STATE", cond);
			}
		if (left != 1 || self != 1)
			{
			printf ("NLVCmk: %d transition(s) left out of DISCARD, %d of them to DISCARD - expected 1 and 1\n", left, self);
			errors++;
			}
		}
		}

	if (changed != want)
		{
		printf ("NLVCmk: '%s': %d rename(s), expected %d - NOT written\n", in, changed, want);
		errors++;
		return 0;
		}
	if (errors)
		return 0;
	if (Ema_Model_Write (m, (char *) out) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLVCmk: write of %s failed: %s\n", out, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLVCmk: wrote %s.pr.m (%d rename(s))\n", out, changed);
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
		printf ("NLVCmk: cannot read node model '%s': %s\n", in, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLVCmk: read node model '%s'\n", in);
	for (t = 0; t < 2; t++)
		{
		n = 0;
		Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (types [t]), &n, EMAC_EOL);
		for (i = 0; i < n; i++)
			{
			EmaT_Object_Id	mod = Ema_Object_Nth (m, types [t], i);
			char			name [256], pm [256];
			const char*		to;
			int				beg = -1, beg2 = -1, bi = -1, bi2 = -2;

			name [0] = pm [0] = '\0';
			Ema_Object_Attr_Get (m, mod, "name", COMP_CONTENTS, name, EMAC_EOL);
			Ema_Object_Attr_Get (m, mod, "process model", COMP_CONTENTS, pm, EMAC_EOL);
			check ("process model");
			to = renamed (pm, r, nr);
			if (to == 0)
				{
				printf ("NLVCmk:   %s '%s' runs '%s' (left)\n", kinds [t], name, pm);
				continue;
				}
			Ema_Object_Attr_Get (m, mod, "begsim intrpt", COMP_TOGGLE, &beg, EMAC_EOL);
			check ("reading begsim intrpt");
			/* The `intended' flag of an attribute is lost when the attribute is set through
			   EMA (met on the cases 1, 2, 4 rebuild, 2026-12-24): read it, put it back. */
			Ema_Object_Attr_Get (m, mod, "begsim intrpt", COMP_INTENDED, &bi, EMAC_EOL);
			check ("reading begsim intrpt intended");
			Ema_Object_Attr_Set (m, mod, "process model", COMP_CONTENTS, (char *) to, EMAC_EOL);
			check ("process model");
			/* A module whose process model is replaced through EMA can lose its begsim
			   interrupt (met on the token-ring probe): put back exactly what was read. */
			Ema_Object_Attr_Set (m, mod, "begsim intrpt", COMP_TOGGLE, beg, EMAC_EOL);
			check ("begsim intrpt");
			Ema_Object_Attr_Set (m, mod, "begsim intrpt", COMP_INTENDED, bi, EMAC_EOL);
			check ("begsim intrpt intended");
			Ema_Object_Attr_Get (m, mod, "begsim intrpt", COMP_INTENDED, &bi2, EMAC_EOL);
			pm [0] = '\0';
			Ema_Object_Attr_Get (m, mod, "process model", COMP_CONTENTS, pm, EMAC_EOL);
			Ema_Object_Attr_Get (m, mod, "begsim intrpt", COMP_TOGGLE, &beg2, EMAC_EOL);
			printf ("NLVCmk:   %s '%s' now runs '%s'; begsim intrpt toggle %d before, %d after; intended %d before, %d after\n",
				kinds [t], name, pm, beg, beg2, bi, bi2);
			if (strcmp (pm, to) == 0 && beg == beg2 && bi == bi2)
				changed++;
			else
				errors++;
			}
		}
	if (changed != want || errors)
		{
		printf ("NLVCmk: node '%s': %d rename(s), expected %d, %d error(s) - NOT written\n", in, changed, want, errors);
		errors++;
		return 0;
		}
	if (Ema_Model_Write (m, (char *) out) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLVCmk: write of %s failed: %s\n", out, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLVCmk: wrote %s.nd.m (%d rename(s))\n", out, changed);
	return 1;
	}

static int
copy_net (const char* in, const char* out, const struct Rename* r, int nr, int want)
	{
	EmaT_Model_Id		m;
	int					changed = 0, t, n, i;
	static const EmaT_Object_Type	types [] = { OBJ_NT_NODE_FIXED, OBJ_NT_NODE_MOBILE, OBJ_NT_NODE_SAT,
		OBJ_NT_PTSIMP_LINK, OBJ_NT_PTDUP_LINK, OBJ_NT_BU_LINK };
	static const char*	kinds [] = { "fixed node", "mobile node", "satellite node",
		"simplex link", "duplex link", "bus link" };

	m = Ema_Model_Read (MOD_NETWORK, (char *) in);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLVCmk: cannot read network '%s': %s\n", in, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLVCmk: read network '%s'\n", in);
	for (t = 0; t < 6; t++)
		{
		n = 0;
		Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (types [t]), &n, EMAC_EOL);
		printf ("NLVCmk:   %d %s object(s)\n", n, kinds [t]);
		for (i = 0; i < n; i++)
			{
			EmaT_Object_Id	o = Ema_Object_Nth (m, types [t], i);
			char			name [256], mod [256];
			const char*		to;
			int				mi = -1, mi2 = -2;

			name [0] = mod [0] = '\0';
			Ema_Object_Attr_Get (m, o, "name", COMP_CONTENTS, name, EMAC_EOL);
			Ema_Object_Attr_Get (m, o, "model", COMP_CONTENTS, mod, EMAC_EOL);
			check ("model");
			to = renamed (mod, r, nr);
			if (to == 0)
				{
				printf ("NLVCmk:   %s '%s' is a '%s' (left)\n", kinds [t], name, mod);
				continue;
				}
			Ema_Object_Attr_Get (m, o, "model", COMP_INTENDED, &mi, EMAC_EOL);
			check ("reading model intended");
			Ema_Object_Attr_Set (m, o, "model", COMP_CONTENTS, (char *) to, EMAC_EOL);
			check ("model");
			Ema_Object_Attr_Set (m, o, "model", COMP_INTENDED, mi, EMAC_EOL);
			check ("model intended");
			mod [0] = '\0';
			Ema_Object_Attr_Get (m, o, "model", COMP_CONTENTS, mod, EMAC_EOL);
			Ema_Object_Attr_Get (m, o, "model", COMP_INTENDED, &mi2, EMAC_EOL);
			printf ("NLVCmk:   %s '%s' is now a '%s'; model intended %d before, %d after\n", kinds [t], name, mod, mi, mi2);
			if (strcmp (mod, to) == 0 && mi == mi2)
				changed++;
			else
				errors++;
			}
		}
	if (changed != want || errors)
		{
		printf ("NLVCmk: network '%s': %d rename(s), expected %d, %d error(s) - NOT written\n", in, changed, want, errors);
		errors++;
		return 0;
		}
	if (Ema_Model_Write (m, (char *) out) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLVCmk: write of %s failed: %s\n", out, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLVCmk: wrote %s.nt.m (%d rename(s))\n", out, changed);
	return 1;
	}

static int
copy_probe (const char* in, const char* out, const char* net, int all_values)
	{
	EmaT_Model_Id	m;
	char			cur [512];
	static const EmaT_Object_Type	ptypes [] = { OBJ_PB_SPROBE, OBJ_PB_GSPROBE };
	static const char*	pkinds [] = { "statistic probe", "global statistic probe" };
	int				t, n, i, set = 0;

	m = Ema_Model_Read (MOD_PROBES, (char *) in);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLVCmk: cannot read probe list '%s': %s\n", in, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	cur [0] = '\0';
	Ema_Model_Attr_Get (m, "network name", COMP_CONTENTS, cur, EMAC_EOL);
	check ("reading network name");
	printf ("NLVCmk: probe list '%s' names network '%s'\n", in, cur);
	Ema_Model_Attr_Set (m, "network name", COMP_CONTENTS, (char *) net, EMAC_EOL);
	check ("network name");
	cur [0] = '\0';
	Ema_Model_Attr_Get (m, "network name", COMP_CONTENTS, cur, EMAC_EOL);
	if (strcmp (cur, net) != 0 || errors)
		{
		printf ("NLVCmk: probe list: network name is '%s' - NOT written\n", cur);
		errors++;
		return 0;
		}
	/* Added 2026-12-24 (ours): with a fifth argument "normal" every statistic probe records every
	   value instead of the probe list's own bucketed mode.  Each probe's old mode is printed, and
	   nothing is written unless every probe then reads back "normal". */
	for (t = 0; t < 2; t++)
		{
		n = 0;
		Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (ptypes [t]), &n, EMAC_EOL);
		printf ("NLVCmk:   %d %s(s)\n", n, pkinds [t]);
		for (i = 0; all_values && i < n; i++)
			{
			EmaT_Object_Id	o = Ema_Object_Nth (m, ptypes [t], i);
			char			nm [256], mode [256];

			nm [0] = mode [0] = '\0';
			Ema_Object_Attr_Get (m, o, "name", COMP_CONTENTS, nm, EMAC_EOL);
			Ema_Object_Attr_Get (m, o, "capture mode", COMP_CONTENTS, mode, EMAC_EOL);
			check ("reading capture mode");
			Ema_Object_Attr_Set (m, o, "capture mode", COMP_CONTENTS, "normal", EMAC_EOL);
			check ("capture mode");
			printf ("NLVCmk:     probe '%s': capture mode '%s' -> ", nm, mode);
			mode [0] = '\0';
			Ema_Object_Attr_Get (m, o, "capture mode", COMP_CONTENTS, mode, EMAC_EOL);
			printf ("'%s'\n", mode);
			if (strcmp (mode, "normal") != 0)
				errors++;
			else
				set++;
			}
		}
	if (errors)
		{
		printf ("NLVCmk: probe list: a capture mode could not be set - NOT written\n");
		return 0;
		}
	if (Ema_Model_Write (m, (char *) out) == EMAC_COMPCODE_FAILURE)
		{
		printf ("NLVCmk: write of %s failed: %s\n", out, EmaS_Error_Condition);
		errors++;
		return 0;
		}
	printf ("NLVCmk: wrote %s.pb.m naming network '%s' (%d capture mode(s) set to normal)\n", out, cur, set);
	return 1;
	}

int main (int argc, char* argv[])
	{
	static struct Rename	r [64];
	static char				buf [64][512];
	int						nr = 0, i, want, ok = 0;

	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);
	if (argc < 5)
		{
		printf ("usage: NLVCmk.em.x proc|sink|node|net <in> <out> <want> [from=to ...] | probe <in> <out> <net>\n");
		return 1;
		}
	if (strncmp (argv [3], "NLVC", 4) != 0)
		{
		printf ("NLVCmk: output name '%s' does not start NLVC - refused\n", argv [3]);
		return 1;
		}
	if (strcmp (argv [1], "probe") == 0)
		{
		if (strncmp (argv [4], "NLVC", 4) != 0)
			{
			printf ("NLVCmk: network name '%s' does not start NLVC - refused\n", argv [4]);
			return 1;
			}
		ok = copy_probe (argv [2], argv [3], argv [4], argc > 5 && strcmp (argv [5], "normal") == 0);
		}
	else
		{
		want = atoi (argv [4]);
		for (i = 5; i < argc && nr < 64; i++)
			{
			char*	eq;

			strncpy (buf [nr], argv [i], 511);
			eq = strchr (buf [nr], '=');
			if (eq == 0 || (strncmp (eq + 1, "NLVC", 4) != 0 && strncmp (eq + 1, "NLWD", 4) != 0))
				{
				printf ("NLVCmk: '%s' is not from=NLVC... or from=NLWD... - refused\n", argv [i]);
				return 1;
				}
			*eq = '\0';
			r [nr].from = buf [nr];
			r [nr].to = eq + 1;
			nr++;
			}
		if (strcmp (argv [1], "proc") == 0)			ok = copy_process (argv [2], argv [3], r, nr, want, 0);
		else if (strcmp (argv [1], "sink") == 0)	ok = copy_process (argv [2], argv [3], r, nr, want, 1);
		else if (strcmp (argv [1], "node") == 0)	ok = copy_node (argv [2], argv [3], r, nr, want);
		else if (strcmp (argv [1], "net") == 0)		ok = copy_net (argv [2], argv [3], r, nr, want);
		else
			{
			printf ("NLVCmk: unknown mode '%s'\n", argv [1]);
			return 1;
			}
		}
	printf ("NLVCmk: %s, %d error(s)\n", ok ? "DONE" : "NOTHING WRITTEN", errors);
	return ok ? 0 : 2;
	}
