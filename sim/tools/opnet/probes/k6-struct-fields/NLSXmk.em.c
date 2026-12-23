/* NLSXmk.em.c - builds the structure-field and model-mutex probe for NetLab.
 *
 * PROVENANCE: ours.  Derived from sim/tools/opnet/probes/k81-field-width/NLFDmk.em.c (same node,
 * network and state machine; the process code is new).
 *
 * Questions (netlab findings K6 and K110): what the kernel does with a structure field -- when
 * it calls the model's copy and deallocation procedures, whether an access hands out the stored
 * block or a copy, what a get leaves in the packet, what size it charges -- asked of the format
 * the reference's own WLAN MAC uses (wlan_mac, field "Wlan Header", wlan_mac.pr.c:3074) and of a
 * numbered field; and what op_prg_mt_mutex_create returns to a model compiled as the reference
 * compiles one (op_kp_cover.h:1488-1516).
 *
 * The process code is nlsx_fb.c (function block) and nlsx_code.c (begsim, processor `pa' only)
 * beside this file, as string lists; sim/modules/refport/tests/k6_struct_probe.c is the same
 * text compiled against our kernel.
 *
 * usage: NLSXmk.dev32.i0.em.x <base>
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
		printf ("nlsx: cannot create a process model: %s\n", EmaS_Error_Condition);
		return 0;
		}

	sv = (Prg_List *) prg_list_create ();
	tv = (Prg_List *) prg_list_create ();
	prg_list_strings_append (tv,
		"int\t\t\tme_a;",
		"char\t\t\tmyname [128];",
		"PrgT_Mutex*\t\tmx;",
		"int\t\t\tidx;",
		"Packet*\t\t\tpk; Packet* cp; Packet* un; Packet* pk2;",
		"NlsxT_Hdr*\t\th; NlsxT_Hdr* a; NlsxT_Hdr* c; NlsxT_Hdr* g;",
		"const NlsxT_Hdr*\tro;",
		"Compcode\t\trc; Compcode rc2;",
		PRGC_NIL);

	hb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (hb,
		"#include <stdio.h>",
		"#include <string.h>",
		"typedef struct { int retry; int seq; } NlsxT_Hdr;",
		PRGC_NIL);

	fb  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (fb,
		"static int nlsx_copies = 0;",
		"static int nlsx_frees = 0;",
		"",
		"static void *",
		"nlsx_copy (void * org, size_t size)",
		"\t{",
		"\tvoid *\tp;",
		"\tnlsx_copies++;",
		"\tp = op_prg_mem_alloc (size);",
		"\tmemcpy (p, org, size);",
		"\treturn p;",
		"\t}",
		"",
		"static void",
		"nlsx_free (void * p)",
		"\t{",
		"\tnlsx_frees++;",
		"\top_prg_mem_free (p);",
		"\t}",
		"",
		"static NlsxT_Hdr *",
		"nlsx_hdr (int seq)",
		"\t{",
		"\tNlsxT_Hdr *\th;",
		"\th = (NlsxT_Hdr *) op_prg_mem_alloc (sizeof (NlsxT_Hdr));",
		"\th->retry = 0;",
		"\th->seq = seq;",
		"\treturn h;",
		"\t}",
		PRGC_NIL);
	db  = (Prg_List *) prg_list_create ();
	tb  = (Prg_List *) prg_list_create ();
	cp  = (Prg_List *) prg_list_create ();
	mc  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (mc,
		"netlab structure-field probe.  Not a model: a measurement harness.",
		PRGC_NIL);
	ef  = (Prg_List *) prg_list_create ();
	pf  = (Prg_List *) prg_list_create ();
	od  = (Prg_List *) prg_list_create ();
	odd = (Prg_List *) prg_list_create ();

	code = (Prg_List *) prg_list_create ();
	prg_list_strings_append (code,
		"myname[0] = '\\0';",
		"op_ima_obj_attr_get (op_id_self (), \"name\", myname);",
		"me_a = (strcmp (myname, \"pa\") == 0);",
		"if (me_a)",
		"\t{",
		"\tprintf (\"NLSX START success=%d failure=%d\\n\", (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);",
		"\tmx = op_prg_mt_mutex_create (OPC_MT_MUTEX_READER_WRITER, 0, \"NLSX Mutex\");",
		"\tprintf (\"NLSX M: mutex_create nil=%d one=%d\\n\", (int) (mx == OPC_NIL), (int) (mx == (PrgT_Mutex *) 0x1));",
		"\top_prg_mt_mutex_lock (mx, OPC_MT_MUTEX_LOCK_WRITER);",
		"\top_prg_mt_mutex_unlock (mx);",
		"\top_prg_mt_mutex_lock (mx, OPC_MT_MUTEX_LOCK_READER);",
		"\top_prg_mt_mutex_unlock (mx);",
		"\tprintf (\"NLSX M: lock and unlock returned\\n\");",
		"\tidx = op_pk_name_to_index (\"wlan_mac\", \"Wlan Header\");",
		"\tpk = op_pk_create_fmt (\"wlan_mac\");",
		"\tprintf (\"NLSX F: index=%d fresh total_size=%d is_set=%d type=%d struct=%d\\n\", idx, (int) op_pk_total_size_get (pk),",
		"\t\t(int) op_pk_fd_is_set (pk, idx), (int) op_pk_fd_type (pk, idx), (int) OPC_FIELD_TYPE_STRUCT);",
		"\th = nlsx_hdr (7);",
		"\trc = op_pk_fd_set_ptr (pk, idx, h, OPC_FIELD_SIZE_UNCHANGED, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));",
		"\tprintf (\"NLSX S1: fd_set_ptr unchanged rc=%d total_size=%d is_set=%d copies=%d frees=%d\\n\", (int) rc,",
		"\t\t(int) op_pk_total_size_get (pk), (int) op_pk_fd_is_set (pk, idx), nlsx_copies, nlsx_frees);",
		"\ta = OPC_NIL;",
		"\trc = op_pk_fd_access_ptr (pk, idx, (void **) &a);",
		"\tprintf (\"NLSX A1: access_ptr rc=%d same=%d seq=%d copies=%d\\n\", (int) rc, (int) (a == h), a ? a->seq : -1, nlsx_copies);",
		"\tcp = op_pk_copy (pk);",
		"\tprintf (\"NLSX C1: copy copies=%d frees=%d total_size=%d\\n\", nlsx_copies, nlsx_frees, (int) op_pk_total_size_get (cp));",
		"\tc = OPC_NIL;",
		"\trc = op_pk_fd_access_ptr (cp, idx, (void **) &c);",
		"\tprintf (\"NLSX C2: access_ptr on the copy rc=%d same_as_orig=%d seq=%d\\n\", (int) rc, (int) (c == h), c ? c->seq : -1);",
		"\tif (c) c->retry = 1;",
		"\tprintf (\"NLSX C3: write through the copy orig_retry=%d copy_retry=%d\\n\", h->retry, c ? c->retry : -1);",
		"\tro = OPC_NIL;",
		"\trc = op_pk_fd_access_read_only_ptr (cp, idx, (const void **) &ro);",
		"\tprintf (\"NLSX R1: read_only_ptr rc=%d same_as_access=%d copies=%d\\n\", (int) rc, (int) (ro == c), nlsx_copies);",
		"\tg = OPC_NIL;",
		"\trc = op_pk_fd_get_ptr (cp, idx, (void **) &g);",
		"\tprintf (\"NLSX G1: get_ptr rc=%d same_as_access=%d retry=%d copies=%d frees=%d is_set=%d total_size=%d\\n\", (int) rc,",
		"\t\t(int) (g == c), g ? g->retry : -1, nlsx_copies, nlsx_frees, (int) op_pk_fd_is_set (cp, idx), (int) op_pk_total_size_get (cp));",
		"\top_pk_destroy (cp);",
		"\tprintf (\"NLSX D1: destroy of the got-from copy frees=%d\\n\", nlsx_frees);",
		"\tif (g) nlsx_free (g);",
		"\tun = op_pk_create (0);",
		"\trc = op_pk_fd_set_ptr (un, 3, nlsx_hdr (9), 100, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));",
		"\tprintf (\"NLSX N1: numbered fd 3 size 100 rc=%d total_size=%d type=%d\\n\", (int) rc, (int) op_pk_total_size_get (un),",
		"\t\t(int) op_pk_fd_type (un, 3));",
		"\top_pk_destroy (un);",
		"\tprintf (\"NLSX N2: destroy frees=%d\\n\", nlsx_frees);",
		"\tpk2 = op_pk_create_fmt (\"wlan_mac\");",
		"\trc = op_pk_nfd_set_ptr (pk2, \"Wlan Header\", nlsx_hdr (11), nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));",
		"\ta = OPC_NIL;",
		"\trc2 = op_pk_nfd_access_ptr (pk2, \"Wlan Header\", (void **) &a);",
		"\tprintf (\"NLSX P1: nfd_set_ptr rc=%d nfd_access_ptr rc=%d seq=%d type=%d total_size=%d\\n\", (int) rc, (int) rc2,",
		"\t\ta ? a->seq : -1, (int) op_pk_nfd_type (pk2, \"Wlan Header\"), (int) op_pk_total_size_get (pk2));",
		"\tg = OPC_NIL;",
		"\trc = op_pk_nfd_get_ptr (pk2, \"Wlan Header\", (void **) &g);",
		"\tprintf (\"NLSX P2: nfd_get_ptr rc=%d same_as_access=%d is_set=%d copies=%d frees=%d\\n\", (int) rc, (int) (g == a),",
		"\t\t(int) op_pk_nfd_is_set (pk2, \"Wlan Header\"), nlsx_copies, nlsx_frees);",
		"\tif (g) nlsx_free (g);",
		"\top_pk_destroy (pk2);",
		"\trc = op_pk_fd_set_ptr (pk, idx, nlsx_hdr (13), OPC_FIELD_SIZE_UNCHANGED, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));",
		"\tprintf (\"NLSX O1: set over a set field rc=%d frees=%d\\n\", (int) rc, nlsx_frees);",
		"\top_pk_destroy (pk);",
		"\tprintf (\"NLSX X1: destroy of the original frees=%d copies=%d\\n\", nlsx_frees, nlsx_copies);",
		"\tprintf (\"NLSX DONE\\n\");",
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
		printf ("nlsx: INIT state failed: %s\n", EmaS_Error_Condition);

	idle = Ema_Object_Create (M, OBJ_PR_STATE);
	Ema_Object_Attr_Set (M, idle,
		"name",			COMP_CONTENTS,	"IDLE",
		"Exit Execs",	COMP_CONTENTS,	xcode,
		"status",		COMP_TOGGLE,	EMAC_DISABLED,	/* unforced */
		"position",		COMP_CONTENTS,	pr_position (300.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_DISABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlsx: IDLE state failed: %s\n", EmaS_Error_Condition);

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
		printf ("nlsx: transition failed: %s\n", EmaS_Error_Condition);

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
		printf ("nlsx: self transition failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"state vars",			COMP_CONTENTS,	sv,
		"temp vars",			COMP_CONTENTS,	tv,
		"header block",			COMP_CONTENTS,	hb,
		"function block",		COMP_CONTENTS,	fb,
		"diag block",			COMP_CONTENTS,	db,
		"termination block",	COMP_CONTENTS,	tb,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlsx: code blocks failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"child processes",		COMP_CONTENTS,	cp,
		"model comments",		COMP_CONTENTS,	mc,
		"ext fileset",			COMP_CONTENTS,	ef,
		"packet formats",		COMP_CONTENTS,	pf,
		"simulation attributes",COMP_INTENDED,	EMAC_DISABLED,
		"ODB labels",			COMP_CONTENTS,	od,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlsx: model attrs failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"ODB labels descriptions",			COMP_CONTENTS,	odd,
		"code language",					COMP_CONTENTS,	"C",
		"temp vars in diagnostic block",	COMP_TOGGLE,	EMAC_ENABLED,
		"temp vars in termination block",	COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlsx: model attrs 2 failed: %s\n", EmaS_Error_Condition);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlsx: process write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlsx: wrote %s.pr.m\n", out_base);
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
		printf ("nlsx: pa failed: %s\n", EmaS_Error_Condition);

	pb = Ema_Object_Create (M, OBJ_ND_PROCESSOR);
	Ema_Object_Attr_Set (M, pb,
		"name",				COMP_CONTENTS,	"pb",
		"process model",	COMP_CONTENTS,	(char *) proc,
		"begsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"endsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"position",			COMP_CONTENTS,	nd_position (160.0, 60.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlsx: pb failed: %s\n", EmaS_Error_Condition);

	comments = (Prg_List *) prg_list_create ();
	prg_list_strings_append (comments, "netlab structure-field probe node: two identical probe processors.", PRGC_NIL);
	keywords = (Prg_List *) prg_list_create ();
	prg_list_strings_append (keywords, "node", "netlab", PRGC_NIL);

	Ema_Model_Attr_Set (M,
		"model comments",	COMP_CONTENTS,	comments,
		"keywords",			COMP_CONTENTS,	keywords,
		"fixed icon",		COMP_CONTENTS,	"node",
		"tooltip",			COMP_CONTENTS,	"netlab structure-field probe",
		"doc file",			COMP_CONTENTS,	"nt_node",
		EMAC_EOL);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlsx: node write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlsx: wrote %s.nd.m\n", out_base);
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
		"x position",	COMP_CONTENTS,				(double) 0,
		"y position",	COMP_CONTENTS,				(double) 0,
		"x span",		COMP_CONTENTS,				(double) 100,
		"y span",		COMP_CONTENTS,				(double) 100,
		"subnet",		COMP_CONTENTS,				top,
		"view stack",	COMP_ARRAY_CONTENTS (0),	subview,
		"grid unit",	COMP_CONTENTS,				OPC_GRID_UNIT_METER,
		EMAC_EOL);

	nd = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);
	Ema_Object_Attr_Set (M, nd,
		"name",			COMP_CONTENTS,	"probe",
		"model",		COMP_CONTENTS,	(char *) node_model,
		"x position",	COMP_CONTENTS,	(double) 50,
		"y position",	COMP_CONTENTS,	(double) 50,
		"subnet",		COMP_CONTENTS,	sub,
		EMAC_EOL);

	e1 = (Prg_List *) prg_list_create ();
	e2 = (Prg_List *) prg_list_create ();
	e3 = (Prg_List *) prg_list_create ();
	Ema_Model_Attr_Set (M,
		"ext fileset",		COMP_CONTENTS,	e1,
		"keywords list",	COMP_CONTENTS,	e2,
		"view subnet",		COMP_CONTENTS,	sub,
		"view index list",	COMP_CONTENTS,	e3,
		EMAC_EOL);

	if (Ema_Model_Write (M, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlsx: network write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlsx: wrote network '%s'\n", base);
	return 1;
	}

int
main (int argc, char* argv [])
	{
	char	base [64], proc [80], node [80];

	if (argc < 2)
		{
		printf ("usage: NLSXmk.em.x <base>\n");
		return 1;
		}
	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);

	strcpy (base, argv [1]);
	sprintf (proc, "%sP", base);
	sprintf (node, "%sN", base);

	if (!write_probe_process (proc))		return 1;
	if (!write_node_model (node, proc))		return 1;
	if (!write_network (base, node))		return 1;
	printf ("nlsx: ALL WRITTEN\n");
	return 0;
	}
