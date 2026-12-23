/* NLGQmk.em.c - builds the position and distribution-name probe for NetLab.
 *
 * PROVENANCE: ours.  Derived from NLFDmk.em.c (sim/tools/opnet/probes/k81-field-width/), itself
 * from ~/netlab-oracles/opnet/ema/src/NLENCmk.em.c; the process, node and network are new.
 *
 * Two questions, one submission (2026-12-23):
 *  G  op_ima_obj_pos_get: what are the six results for a node -- latitude, longitude, altitude,
 *     and the last three, which ima_prim_prototypes.h:26-28 names geo_x, geo_y, geo_z -- for nodes
 *     placed by x/y position in a subnet whose grid unit is DEGREES (the top) and in one whose
 *     grid unit is METRES (`lab`, placed at x 30, y 40 inside the top), with and without an altitude?  The
 *     same six asked of a MODULE, and of the subnet; and prg_geo_lat_long_alt_to_geoxyz of the
 *     node's own latitude, longitude and altitude, beside them.
 *  P  prg_tfile_name_list_get (PrgC_Tfile_Type_Pdf_Sim): the list oms_dist_load reads on its first
 *     call (utilities/oms/oms_dist_support.ex.c:525) -- its size and every element, in order.
 * Every node runs the same process; each prints its G lines at begsim, and the node named g0
 * prints the P lines.
 *
 * usage: NLGQmk.dev32.i0.em.x <base>
 *        op_runsim -net_name <base> -duration 1 -seed 11 -noprompt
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

static EmaT_Object_Id
pr_position (double x, double y)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (M, OBJ_PR_POS);
	Ema_Object_Attr_Set (M, o, "x", COMP_CONTENTS, x, "y", COMP_CONTENTS, y, EMAC_EOL);
	return o;
	}

static EmaT_Object_Id
nd_position (double x, double y)
	{
	EmaT_Object_Id	o;

	o = Ema_Object_Create (M, OBJ_ND_POS);
	Ema_Object_Attr_Set (M, o, "x", COMP_CONTENTS, x, "y", COMP_CONTENTS, y, EMAC_EOL);
	return o;
	}

/* ------------------------------------------------------------ the process */

static int
write_probe_process (const char* out_base)
	{
	EmaT_Object_Id	init, idle, tr, tr2;
	Prg_List*		sv;
	Prg_List*		tv;
	Prg_List*		hb;
	Prg_List*		fb;
	Prg_List*		db;
	Prg_List*		tb;
	Prg_List*		cp;
	Prg_List*		mc;
	Prg_List*		ef;
	Prg_List*		pf;
	Prg_List*		od;
	Prg_List*		odd;
	Prg_List*		code;
	Prg_List*		xcode;

	M = Ema_Model_Create (MOD_PROCESS);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlgq: cannot create a process model: %s\n", EmaS_Error_Condition);
		return 0;
		}

	sv = (Prg_List *) prg_list_create ();
	tv = (Prg_List *) prg_list_create ();
	prg_list_strings_append (tv,
		"char\t\t\tmyname [128];",
		"char\t\t\tnodename [128];",
		"Objid\t\t\tself, node, subnet;",
		"double\t\t\tax, ay, aalt;",
		"double\t\t\tlat, lon, alt, gx, gy, gz;",
		"double\t\t\tcx, cy, cz;",
		"Compcode\t\trc;",
		"PrgT_Compcode\tprc;",
		"PrgT_List*\t\tnames;",
		"int\t\t\t\ti, n;",
		PRGC_NIL);

	hb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (hb,
		"#include <stdio.h>",
		"#include <string.h>",
		"#include <prg_geo.h>",
		"#include <prg_file_funcs.h>",
		"static void nlgq_pos (const char* who, const char* what, Objid obj);",
		PRGC_NIL);

	fb  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (fb,
		"static void",
		"nlgq_pos (const char* who, const char* what, Objid obj)",
		"\t{",
		"\tdouble\tlat = -999, lon = -999, alt = -999, gx = -999, gy = -999, gz = -999;",
		"\tdouble\tcx = -999, cy = -999, cz = -999;",
		"\tCompcode\trc;",
		"\tPrgT_Compcode\tprc;",
		"\tFIN (nlgq_pos (who, what, obj));",
		"\trc = op_ima_obj_pos_get (obj, &lat, &lon, &alt, &gx, &gy, &gz);",
		"\tprintf (\"NLGQ G %s %s rc=%d lat=%.12g lon=%.12g alt=%.12g gx=%.12g gy=%.12g gz=%.12g\\n\", who, what, (int) rc, lat, lon, alt, gx, gy, gz);",
		"\tprc = prg_geo_lat_long_alt_to_geoxyz (lat, lon, alt, &cx, &cy, &cz);",
		"\tprintf (\"NLGQ C %s %s prc=%d cx=%.12g cy=%.12g cz=%.12g\\n\", who, what, (int) prc, cx, cy, cz);",
		"\tfflush (stdout);",
		"\tFOUT;",
		"\t}",
		PRGC_NIL);
	db  = (Prg_List *) prg_list_create ();
	tb  = (Prg_List *) prg_list_create ();
	cp  = (Prg_List *) prg_list_create ();
	mc  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (mc,
		"netlab position and distribution-name probe.  Not a model: a measurement harness.",
		PRGC_NIL);
	ef  = (Prg_List *) prg_list_create ();
	pf  = (Prg_List *) prg_list_create ();
	od  = (Prg_List *) prg_list_create ();
	odd = (Prg_List *) prg_list_create ();

	code = (Prg_List *) prg_list_create ();
	prg_list_strings_append (code,
		"self = op_id_self ();",
		"node = op_topo_parent (self);",
		"subnet = op_topo_parent (node);",
		"myname[0] = '\\0'; nodename[0] = '\\0';",
		"op_ima_obj_attr_get (self, \"name\", myname);",
		"op_ima_obj_attr_get (node, \"name\", nodename);",
		"ax = -999; ay = -999; aalt = -999;",
		"op_ima_obj_attr_get (node, \"x position\", &ax);",
		"op_ima_obj_attr_get (node, \"y position\", &ay);",
		"op_ima_obj_attr_get (node, \"altitude\", &aalt);",
		"printf (\"NLGQ A %s xpos=%.12g ypos=%.12g altitude=%.12g\\n\", nodename, ax, ay, aalt);",
		"nlgq_pos (nodename, \"node\", node);",
		"nlgq_pos (nodename, \"module\", self);",
		"nlgq_pos (nodename, \"subnet\", subnet);",
		"if (strcmp (nodename, \"g0\") == 0)",
		"\t{",
		"\tprintf (\"NLGQ R earth_radius=%.12g\\n\", prg_geo_earth_radius ());",
		"\tnames = prg_tfile_name_list_get (PrgC_Tfile_Type_Pdf_Sim);",
		"\tn = (names == OPC_NIL) ? -1 : prg_list_size (names);",
		"\tprintf (\"NLGQ P size=%d\\n\", n);",
		"\tfor (i = 0; i < n; i++)",
		"\t\tprintf (\"NLGQ P %d [%s]\\n\", i, (const char *) prg_list_access (names, i));",
		"\tprintf (\"NLGQ DONE\\n\");",
		"\t}",
		"fflush (stdout);",
		PRGC_NIL);

	xcode = (Prg_List *) prg_list_create ();
	prg_list_strings_append (xcode,
		"/* nothing: the probe is the init state */",
		PRGC_NIL);

	init = Ema_Object_Create (M, OBJ_PR_STATE);
	Ema_Object_Attr_Set (M, init,
		"name",			COMP_CONTENTS,	"INIT",
		"Enter Execs",	COMP_CONTENTS,	code,
		/* MEASURED 2026-12-22: the toggle ENABLED is FORCED.  NLRNGmk.em.c has the two the
		 * other way round under comments that say the opposite; it never noticed because its
		 * process is never interrupted.  The first run of this probe did: with IDLE "enabled"
		 * the process looped IDLE -> IDLE at t = 0.125 without ever blocking. */
		"status",		COMP_TOGGLE,	EMAC_ENABLED,	/* forced */
		"position",		COMP_CONTENTS,	pr_position (100.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlgq: INIT state failed: %s\n", EmaS_Error_Condition);

	idle = Ema_Object_Create (M, OBJ_PR_STATE);
	Ema_Object_Attr_Set (M, idle,
		"name",			COMP_CONTENTS,	"IDLE",
		"Exit Execs",	COMP_CONTENTS,	xcode,
		"status",		COMP_TOGGLE,	EMAC_DISABLED,	/* unforced */
		"position",		COMP_CONTENTS,	pr_position (300.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_DISABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlgq: IDLE state failed: %s\n", EmaS_Error_Condition);

	tr = Ema_Object_Create (M, OBJ_PR_TRANS);
	Ema_Object_Attr_Set (M, tr,
		"name",			COMP_CONTENTS,				"tr_0",
		"condition",	COMP_CONTENTS,				"",
		"condition",	COMP_INTENDED,				EMAC_DISABLED,
		"executive",	COMP_CONTENTS,				"",
		"executive",	COMP_INTENDED,				EMAC_DISABLED,
		"src state",	COMP_CONTENTS,				init,
		"dest state",	COMP_CONTENTS,				idle,
		"path",			COMP_ARRAY_CONTENTS (0),	pr_position (100.0, 100.0),
		"path",			COMP_ARRAY_CONTENTS (1),	pr_position (300.0, 100.0),
		"label pos",	COMP_CONTENTS,				pr_position (200.0, 90.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlgq: transition failed: %s\n", EmaS_Error_Condition);

	/* IDLE back to itself on every interrupt */
	tr2 = Ema_Object_Create (M, OBJ_PR_TRANS);
	Ema_Object_Attr_Set (M, tr2,
		"name",			COMP_CONTENTS,				"tr_1",
		"condition",	COMP_CONTENTS,				"",
		"condition",	COMP_INTENDED,				EMAC_DISABLED,
		"executive",	COMP_CONTENTS,				"",
		"executive",	COMP_INTENDED,				EMAC_DISABLED,
		"src state",	COMP_CONTENTS,				idle,
		"dest state",	COMP_CONTENTS,				idle,
		"path",			COMP_ARRAY_CONTENTS (0),	pr_position (300.0, 100.0),
		"path",			COMP_ARRAY_CONTENTS (1),	pr_position (340.0, 60.0),
		"path",			COMP_ARRAY_CONTENTS (2),	pr_position (300.0, 100.0),
		"label pos",	COMP_CONTENTS,				pr_position (340.0, 50.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlgq: self transition failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"state vars",			COMP_CONTENTS,	sv,
		"temp vars",			COMP_CONTENTS,	tv,
		"header block",			COMP_CONTENTS,	hb,
		"function block",		COMP_CONTENTS,	fb,
		"diag block",			COMP_CONTENTS,	db,
		"termination block",	COMP_CONTENTS,	tb,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlgq: code blocks failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"child processes",		COMP_CONTENTS,	cp,
		"model comments",		COMP_CONTENTS,	mc,
		"ext fileset",			COMP_CONTENTS,	ef,
		"packet formats",		COMP_CONTENTS,	pf,
		"simulation attributes",COMP_INTENDED,	EMAC_DISABLED,
		"ODB labels",			COMP_CONTENTS,	od,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlgq: model attrs failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"ODB labels descriptions",			COMP_CONTENTS,	odd,
		"code language",					COMP_CONTENTS,	"C",
		"temp vars in diagnostic block",	COMP_TOGGLE,	EMAC_ENABLED,
		"temp vars in termination block",	COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlgq: model attrs 2 failed: %s\n", EmaS_Error_Condition);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlgq: process write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlgq: wrote %s.pr.m\n", out_base);
	return 1;
	}

/* --------------------------------------------------------------- the node */

static int
write_node_model (const char* out_base, const char* proc)
	{
	EmaT_Object_Id	pa, pb;
	Prg_List*		comments;
	Prg_List*		keywords;

	M = Ema_Model_Create (MOD_NODE);

	pa = Ema_Object_Create (M, OBJ_ND_PROCESSOR);
	Ema_Object_Attr_Set (M, pa,
		"name",				COMP_CONTENTS,	"pa",
		"process model",	COMP_CONTENTS,	(char *) proc,
		"begsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"endsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"position",			COMP_CONTENTS,	nd_position (60.0, 60.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlgq: pa failed: %s\n", EmaS_Error_Condition);

	comments = (Prg_List *) prg_list_create ();
	prg_list_strings_append (comments, "netlab position probe node: one probe processor.", PRGC_NIL);
	keywords = (Prg_List *) prg_list_create ();
	prg_list_strings_append (keywords, "node", "netlab", PRGC_NIL);

	Ema_Model_Attr_Set (M,
		"model comments",	COMP_CONTENTS,	comments,
		"keywords",			COMP_CONTENTS,	keywords,
		"fixed icon",		COMP_CONTENTS,	"node",
		"tooltip",			COMP_CONTENTS,	"netlab position probe",
		"doc file",			COMP_CONTENTS,	"nt_node",
		EMAC_EOL);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlgq: node write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlgq: wrote %s.nd.m\n", out_base);
	return 1;
	}

/* ------------------------------------------------------------ the network */

static int
write_network (const char* base, const char* node_model)
	{
	EmaT_Object_Id	top, topview, sub, subview, nd;
	Prg_List*		e1;
	Prg_List*		e2;
	Prg_List*		e3;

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

	sub		= Ema_Object_Create (M, OBJ_NT_SUBNET_FIX);
	subview	= Ema_Object_Create (M, OBJ_NT_SUBNET_VIEW);
	Ema_Object_Attr_Set (M, sub,
		"name",			COMP_CONTENTS,				"lab",
		"x position",	COMP_CONTENTS,				(double) 30,
		"y position",	COMP_CONTENTS,				(double) 40,
		"x span",		COMP_CONTENTS,				(double) 100,
		"y span",		COMP_CONTENTS,				(double) 100,
		"subnet",		COMP_CONTENTS,				top,
		"view stack",	COMP_ARRAY_CONTENTS (0),	subview,
		"grid unit",	COMP_CONTENTS,				OPC_GRID_UNIT_METER,
		EMAC_EOL);

	/* Four nodes in the top subnet (grid unit degrees) and four in `lab` (metres). */
	{
	static const struct { const char* name; int in_lab; double x, y, alt; } P [] = {
		{"g0", 0,   0.0,    0.0,     0.0},
		{"g1", 0,  10.0,   20.0,   100.0},
		{"g2", 0,  75.5,   45.25, 1000.0},
		{"g3", 0, 179.0,  -60.0,     0.0},
		{"m0", 1,     0.0,     0.0,   0.0},
		{"m1", 1,   100.0,     0.0,   0.0},
		{"m2", 1,     0.0,   100.0,   0.0},
		{"m3", 1,   100.0,   100.0, 500.0}};
	int	k;
	for (k = 0; k < (int) (sizeof P / sizeof P [0]); k++)
		{
		nd = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);
		Ema_Object_Attr_Set (M, nd,
			"name",			COMP_CONTENTS,	(char *) P [k].name,
			"model",		COMP_CONTENTS,	(char *) node_model,
			"x position",	COMP_CONTENTS,	P [k].x,
			"y position",	COMP_CONTENTS,	P [k].y,
			"subnet",		COMP_CONTENTS,	P [k].in_lab ? sub : top,
			EMAC_EOL);
		if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
			printf ("nlgq: node %s failed: %s\n", P [k].name, EmaS_Error_Condition);
		/* separately, so that a refusal of the attribute cannot take the position with it */
		Ema_Object_Attr_Set (M, nd, "altitude", COMP_CONTENTS, P [k].alt, EMAC_EOL);
		if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
			printf ("nlgq: node %s altitude failed: %s\n", P [k].name, EmaS_Error_Condition);
		}
	}

	e1 = (Prg_List *) prg_list_create ();
	e2 = (Prg_List *) prg_list_create ();
	e3 = (Prg_List *) prg_list_create ();
	Ema_Model_Attr_Set (M,
		"ext fileset",		COMP_CONTENTS,	e1,
		"keywords list",	COMP_CONTENTS,	e2,
		"view subnet",		COMP_CONTENTS,	top,
		"view index list",	COMP_CONTENTS,	e3,
		EMAC_EOL);

	if (Ema_Model_Write (M, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlgq: network write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlgq: wrote network '%s'\n", base);
	return 1;
	}

int
main (int argc, char* argv [])
	{
	char	base [64], proc [80], node [80];

	if (argc < 2)
		{
		printf ("usage: NLGQmk.em.x <base>\n");
		return 1;
		}
	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);

	strcpy (base, argv [1]);
	sprintf (proc, "%sP", base);
	sprintf (node, "%sN", base);

	if (!write_probe_process (proc))		return 1;
	if (!write_node_model (node, proc))		return 1;
	if (!write_network (base, node))		return 1;
	printf ("nlgq: ALL WRITTEN\n");
	return 0;
	}
