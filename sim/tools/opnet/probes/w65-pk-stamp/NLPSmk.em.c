/* NLPSmk.em.c - builds the packet-stamp probe for NetLab (finding W65).
 *
 * PROVENANCE: ours.  Derived from sim/tools/opnet/probes/k6-struct-fields/NLPSmk.em.c (same node,
 * network and state machine; the process code is new).
 *
 * Question (netlab finding W65): what op_pk_stamp_time_get returns for a packet nothing stamped.
 * The reference reads the body's _op_stamp_time (op_kp_cover.h:1000, p_pk_type.h:46); our kernel
 * fails the call and the shim turns that into OPC_DBL_INVALID (3e100). WLAN-11e_study's QoS MAC
 * reaches it with a segment a segmentation buffer made (wlan_mac_hcf.pr.c:4694, :11262-11268,
 * then :9906), so the probe asks it of a fresh packet, of a copy, and of segments, at times other
 * than 0 so that "0", "the creation time" and "the original's stamp" can be told apart:
 *   t = 1.25 s (self interrupt 1): a fresh packet; the same packet stamped; a copy of it; a whole
 *     segment and a partial segment taken from a PK_BNDRY segmentation buffer holding stamped
 *     packets; that whole segment put through a reassembly buffer.
 *   t = 2.5 s (self interrupt 2): the packet created at 1.25 s and never stamped; a segment taken
 *     now from a packet inserted and stamped at 1.25 s; the t = 1.25 s segment re-inserted into a
 *     second segmentation buffer, taken out whole and reassembled -- the path of a frame a station
 *     recovers after a roam and sends again (wlan_mac_hcf.pr.c:11262-11268, :3719, :4694, :8022,
 *     :8141).
 * Every line prints the stamp time and creation time with %.17g and the stamp module.
 *
 * usage: NLPSmk.dev32.i0.em.x <base>
 *        op_runsim -net_name <base> -duration 5 -seed 11 -noprompt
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
		printf ("nlps: cannot create a process model: %s\n", EmaS_Error_Condition);
		return 0;
		}

	sv = (Prg_List *) prg_list_create ();
	tv = (Prg_List *) prg_list_create ();
	prg_list_strings_append (tv,
		"char\t\t\tmyname [128];",
		"Packet*\t\t\tp; Packet* q; Packet* r;",
		PRGC_NIL);

	hb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (hb,
		"#include <stdio.h>",
		"#include <string.h>",
		PRGC_NIL);

	/* File statics, not state variables: only processor `pa' runs the probe, and they carry the
	 * packets and buffers of t = 1.25 s to t = 2.5 s. */
	fb  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (fb,
		"static int\t\tnlps_me_a = 0;",
		"static Packet*\tnlps_fresh = OPC_NIL;\t/* created at 1.25 s, never stamped */",
		"static Packet*\tnlps_seg1 = OPC_NIL;\t/* whole segment taken at 1.25 s */",
		"static Sbhandle\tnlps_sb_late;\t\t\t/* holds a packet stamped at 1.25 s until 2.5 s */",
		"",
		"static void",
		"nlps_show (const char* tag, Packet* pk)",
		"\t{",
		"\tif (pk == OPC_NIL) { printf (\"NLPS %s: nil packet\\n\", tag); return; }",
		"\tprintf (\"NLPS %s: now=%.17g stamp_time=%.17g creation_time=%.17g stamp_mod=%d self=%d size=%d\\n\", tag,",
		"\t\top_sim_time (), (double) op_pk_stamp_time_get (pk), (double) op_pk_creation_time_get (pk),",
		"\t\t(int) op_pk_stamp_mod_get (pk), (int) op_id_self (), (int) op_pk_total_size_get (pk));",
		"\t}",
		PRGC_NIL);
	db  = (Prg_List *) prg_list_create ();
	tb  = (Prg_List *) prg_list_create ();
	cp  = (Prg_List *) prg_list_create ();
	mc  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (mc,
		"netlab packet-stamp probe.  Not a model: a measurement harness.",
		PRGC_NIL);
	ef  = (Prg_List *) prg_list_create ();
	pf  = (Prg_List *) prg_list_create ();
	od  = (Prg_List *) prg_list_create ();
	odd = (Prg_List *) prg_list_create ();

	/* begsim: only `pa' schedules the two interrupts. */
	code = (Prg_List *) prg_list_create ();
	prg_list_strings_append (code,
		"myname[0] = '\\0';",
		"op_ima_obj_attr_get (op_id_self (), \"name\", myname);",
		"nlps_me_a = (strcmp (myname, \"pa\") == 0);",
		"if (nlps_me_a)",
		"\t{",
		"\tprintf (\"NLPS START objid_invalid=%d\\n\", (int) OPC_OBJID_INVALID);",
		"\top_intrpt_schedule_self (1.25, 1);",
		"\top_intrpt_schedule_self (2.5, 2);",
		"\t}",
		"fflush (stdout);",
		PRGC_NIL);

	/* The processor's name is read again here, into a temporary: a file static is shared by `pa'
	 * and `pb' (one process model, one DLL), and pb's begsim, which runs after pa's, set the first
	 * version's flag back to 0, so its first run (2026-12-31) printed only the START line. */
	xcode = (Prg_List *) prg_list_create ();
	prg_list_strings_append (xcode,
		"myname[0] = '\\0';",
		"op_ima_obj_attr_get (op_id_self (), \"name\", myname);",
		"nlps_me_a = (strcmp (myname, \"pa\") == 0);",
		"if (nlps_me_a && op_intrpt_type () == OPC_INTRPT_SELF && op_intrpt_code () == 1)",
		"\t{",
		"\tSbhandle sb; Sbhandle rsm;",
		"\tp = op_pk_create (8000);",
		"\tnlps_show (\"A1 fresh, never stamped\", p);",
		"\tnlps_fresh = op_pk_create (8000);",
		"\tnlps_show (\"A2 fresh, kept for 2.5 s\", nlps_fresh);",
		"\top_pk_stamp (p);",
		"\tnlps_show (\"A3 the same packet stamped\", p);",
		"\tq = op_pk_copy (p);",
		"\tnlps_show (\"A4 copy of the stamped packet\", q);",
		"\top_pk_destroy (q);",
		"\tsb = op_sar_buf_create (OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_PK_BNDRY);",
		"\top_sar_segbuf_pk_insert (sb, p, 0);",
		"\tq = op_pk_create (8000); op_pk_stamp (q);",
		"\top_sar_segbuf_pk_insert (sb, q, 0);",
		"\tnlps_seg1 = op_sar_srcbuf_seg_remove (sb, 8000);",
		"\tprintf (\"NLPS B0: whole segment is the inserted packet=%d\\n\", (int) (nlps_seg1 == p));",
		"\tnlps_show (\"B1 whole segment of a stamped packet\", nlps_seg1);",
		"\tr = op_sar_srcbuf_seg_remove (sb, 3000);",
		"\tnlps_show (\"B2 partial segment of a stamped packet\", r);",
		"\top_pk_destroy (r);",
		"\top_sar_buf_destroy (sb);",
		"\tq = op_pk_copy (nlps_seg1);",
		"\trsm = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);",
		"\top_sar_rsmbuf_seg_insert (rsm, q);",
		"\tr = op_sar_rsmbuf_pk_remove (rsm);",
		"\tnlps_show (\"B3 that segment reassembled\", r);",
		"\tif (r != OPC_NIL) op_pk_destroy (r);",
		"\top_sar_buf_destroy (rsm);",
		"\tnlps_sb_late = op_sar_buf_create (OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_PK_BNDRY);",
		"\tq = op_pk_create (8000); op_pk_stamp (q);",
		"\top_sar_segbuf_pk_insert (nlps_sb_late, q, 0);",
		"\tprintf (\"NLPS A_DONE\\n\");",
		"\t}",
		"if (nlps_me_a && op_intrpt_type () == OPC_INTRPT_SELF && op_intrpt_code () == 2)",
		"\t{",
		"\tSbhandle sb2; Sbhandle rsm2;",
		"\tnlps_show (\"C1 created at 1.25 s, never stamped\", nlps_fresh);",
		"\tp = op_sar_srcbuf_seg_remove (nlps_sb_late, 8000);",
		"\tnlps_show (\"C2 segment taken now of a packet stamped at 1.25 s\", p);",
		"\tif (p != OPC_NIL) op_pk_destroy (p);",
		"\top_sar_buf_destroy (nlps_sb_late);",
		"\tnlps_show (\"D0 the 1.25 s segment, held\", nlps_seg1);",
		"\tsb2 = op_sar_buf_create (OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_PK_BNDRY);",
		"\top_sar_segbuf_pk_insert (sb2, nlps_seg1, 0);",
		"\tq = op_sar_srcbuf_seg_remove (sb2, op_pk_total_size_get (nlps_seg1));",
		"\tnlps_show (\"D1 re-segmented whole\", q);",
		"\trsm2 = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);",
		"\top_sar_rsmbuf_seg_insert (rsm2, q);",
		"\tr = op_sar_rsmbuf_pk_remove (rsm2);",
		"\tprintf (\"NLPS D2: reassembled is the 1.25 s segment=%d\\n\", (int) (r == nlps_seg1));",
		"\tnlps_show (\"D3 reassembled\", r);",
		"\tr = op_sar_rsmbuf_pk_remove (rsm2);",
		"\tprintf (\"NLPS D4: a second remove gives nil=%d\\n\", (int) (r == OPC_NIL));",
		"\top_sar_buf_destroy (sb2);",
		"\top_sar_buf_destroy (rsm2);",
		"\tprintf (\"NLPS DONE\\n\");",
		"\t}",
		"fflush (stdout);",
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
		printf ("nlps: INIT state failed: %s\n", EmaS_Error_Condition);

	idle = Ema_Object_Create (M, OBJ_PR_STATE);
	Ema_Object_Attr_Set (M, idle,
		"name",			COMP_CONTENTS,	"IDLE",
		"Exit Execs",	COMP_CONTENTS,	xcode,
		"status",		COMP_TOGGLE,	EMAC_DISABLED,	/* unforced */
		"position",		COMP_CONTENTS,	pr_position (300.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_DISABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlps: IDLE state failed: %s\n", EmaS_Error_Condition);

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
		printf ("nlps: transition failed: %s\n", EmaS_Error_Condition);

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
		printf ("nlps: self transition failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"state vars",			COMP_CONTENTS,	sv,
		"temp vars",			COMP_CONTENTS,	tv,
		"header block",			COMP_CONTENTS,	hb,
		"function block",		COMP_CONTENTS,	fb,
		"diag block",			COMP_CONTENTS,	db,
		"termination block",	COMP_CONTENTS,	tb,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlps: code blocks failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"child processes",		COMP_CONTENTS,	cp,
		"model comments",		COMP_CONTENTS,	mc,
		"ext fileset",			COMP_CONTENTS,	ef,
		"packet formats",		COMP_CONTENTS,	pf,
		"simulation attributes",COMP_INTENDED,	EMAC_DISABLED,
		"ODB labels",			COMP_CONTENTS,	od,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlps: model attrs failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"ODB labels descriptions",			COMP_CONTENTS,	odd,
		"code language",					COMP_CONTENTS,	"C",
		"temp vars in diagnostic block",	COMP_TOGGLE,	EMAC_ENABLED,
		"temp vars in termination block",	COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlps: model attrs 2 failed: %s\n", EmaS_Error_Condition);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlps: process write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlps: wrote %s.pr.m\n", out_base);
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
		printf ("nlps: pa failed: %s\n", EmaS_Error_Condition);

	pb = Ema_Object_Create (M, OBJ_ND_PROCESSOR);
	Ema_Object_Attr_Set (M, pb,
		"name",				COMP_CONTENTS,	"pb",
		"process model",	COMP_CONTENTS,	(char *) proc,
		"begsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"endsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"position",			COMP_CONTENTS,	nd_position (160.0, 60.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlps: pb failed: %s\n", EmaS_Error_Condition);

	comments = (Prg_List *) prg_list_create ();
	prg_list_strings_append (comments, "netlab packet-stamp probe node: two identical probe processors.", PRGC_NIL);
	keywords = (Prg_List *) prg_list_create ();
	prg_list_strings_append (keywords, "node", "netlab", PRGC_NIL);

	Ema_Model_Attr_Set (M,
		"model comments",	COMP_CONTENTS,	comments,
		"keywords",			COMP_CONTENTS,	keywords,
		"fixed icon",		COMP_CONTENTS,	"node",
		"tooltip",			COMP_CONTENTS,	"netlab packet-stamp probe",
		"doc file",			COMP_CONTENTS,	"nt_node",
		EMAC_EOL);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlps: node write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlps: wrote %s.nd.m\n", out_base);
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
		printf ("nlps: network write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlps: wrote network '%s'\n", base);
	return 1;
	}

int
main (int argc, char* argv [])
	{
	char	base [64], proc [80], node [80];

	if (argc < 2)
		{
		printf ("usage: NLPSmk.em.x <base>\n");
		return 1;
		}
	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);

	strcpy (base, argv [1]);
	sprintf (proc, "%sP", base);
	sprintf (node, "%sN", base);

	if (!write_probe_process (proc))		return 1;
	if (!write_node_model (node, proc))		return 1;
	if (!write_network (base, node))		return 1;
	printf ("nlps: ALL WRITTEN\n");
	return 0;
	}
