/* NLKFmk.em.c - builds the node-failure interrupt probe for NetLab (finding K154; K152 too).
 *
 * PROVENANCE: ours (written for netlab findings K154 and K152).  The EMA scaffolding -- the
 * two-state process, its model attributes, the module replacement, the subnet in metres -- is
 * copied from sim/tools/opnet/probes/k88-k89-bus/NLBUmk.em.c, also ours; the link object follows
 * NLACmk.em.c (sim/tools/opnet/probes/atm-uni-svc-call/), also ours.
 *
 * NOT YET RUN.  Written 2026-12-28 to be batched with the K150, K153 and K2 probes in one VM
 * visit; nothing below has been compiled against the installation.
 *
 * The question: what the kernel delivers to the modules of a node whose `condition' is disabled.
 * Two nodes s0 and s1 of node model NLKF0N -- the library's ethernet_station_adv with every
 * processor and queue given process NLKF0P -- joined by one duplex point-to-point link whose
 * stages are the kernel's defaults dpt_txdel, dpt_propdel, dpt_error and dpt_ecc
 * (dpt_ecc.ps.c:31-33 refuses a packet on OPC_TDA_PT_ND_FAIL).  s0.mac writes s1's `condition'
 * DISABLED at 1.0 s and ENABLED at 2.0 s, as oms_failrec_support.ex.c:549 writes a node's in
 * `Node Only' mode.  Inside that outage, addressed to modules of s1:
 *   self       s1.mac's own self interrupts at 1.25 and 1.5, scheduled at begsim (2.1, 2.5 after)
 *   remote     s0.mac's remote interrupt to s1.mac at 1.3, scheduled at begsim (2.6 after)
 *   forced     s0.mac forces a remote interrupt on s1.mac at 1.6
 *   stream     s1.bursty_gen's packet to s1.eth_mac_intf, sent at begsim with a delay of 1.4
 *              (another with 2.4); eth_mac_intf prints op_strm_pksize of its input streams at 2.1
 *   link       s0.mac sends an ethernet_v2 frame at 0.5, 1.45 and 2.5 over the link: whether
 *              s1.mac's input stream 2 takes the 1.45 one (K152), and whether s1's receiver
 *              busy statistic still drives the statistic wire into s1.mac instat 1
 *   transmit   if s1.mac is invoked at 1.25 it sends a frame to s0: whether s0 takes it, and
 *              whether s1's transmitter busy wire (instat 0, falling) fires
 * s1.mac prints op_strm_pksize of its input streams at 2.1 too.  Every interrupt any module of
 * either node receives is printed on a line that starts "NLKF", with the node's `condition' read
 * at that instant; a kind the kernel withholds from a disabled node is simply missing between
 * the FAIL and RECOVER lines, and a packet it queued instead shows in the QUEUED lines.
 *
 * usage: NLKFmk.dev32.i0.em.x <base>        writes <base>P.pr.m, <base>N.nd.m, <base>.nt.m
 *        op_runsim -net_name <base> -duration 3 -seed 11 -noprompt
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
pr_position (EmaT_Model_Id m, double x, double y)
	{
	EmaT_Object_Id	o;
	o = Ema_Object_Create (m, OBJ_PR_POS);
	Ema_Object_Attr_Set (m, o, "x", COMP_CONTENTS, x, "y", COMP_CONTENTS, y, EMAC_EOL);
	return o;
	}

static EmaT_Object_Id
nt_position (double x, double y)
	{
	EmaT_Object_Id	o;
	o = Ema_Object_Create (M, OBJ_NT_POS);
	Ema_Object_Attr_Set (M, o, "x", COMP_CONTENTS, x, "y", COMP_CONTENTS, y, EMAC_EOL);
	return o;
	}

/* ------------------------------------------------------------ the process */

static int
write_process (const char* out_base)
	{
	EmaT_Model_Id	m;
	EmaT_Object_Id	init, idle, tr, tr2;
	Prg_List		*sv, *tv, *hb, *fb, *db, *tb, *cp, *mc, *ef, *pf, *od, *odd, *code, *xcode;

	m = Ema_Model_Create (MOD_PROCESS);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlkf: cannot create a process model: %s\n", EmaS_Error_Condition);
		return 0;
		}
	sv = (Prg_List *) prg_list_create ();
	tv = (Prg_List *) prg_list_create ();
	prg_list_strings_append (tv,
		"int\t\t\titype, icode;",
		"char\t\t\tmyname [128];",
		"char\t\t\tndname [128];",
		"Objid\t\t\tme, nd, peer;",
		"Packet*\t\tpk;",
		PRGC_NIL);
	hb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (hb,
		"#include <stdio.h>",
		"#include <string.h>",
		"static int\tnlkf_guard;",
		"static Objid nlkf_peer_mac (Objid me);",
		"static void nlkf_say (const char* ndname, const char* myname, const char* what);",
		"static void nlkf_send (const char* ndname, int strm);",
		"static void nlkf_queued (const char* ndname, const char* myname, Objid me);",
		PRGC_NIL);
	fb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (fb,
		"/* the module `mac' of the other node: s0 <-> s1 */",
		"static Objid",
		"nlkf_peer_mac (Objid me)",
		"\t{",
		"\tObjid\tnd, sub, peer;",
		"\tchar\tndname [128];",
		"\tnd = op_topo_parent (me); sub = op_topo_parent (nd);",
		"\tndname [0] = '\\0'; op_ima_obj_attr_get (nd, \"name\", ndname);",
		"\tpeer = op_id_from_name (sub, OPC_OBJTYPE_NDFIX, strcmp (ndname, \"s0\") == 0 ? \"s1\" : \"s0\");",
		"\treturn op_id_from_name (peer, OPC_OBJTYPE_QUEUE, \"mac\");",
		"\t}",
		"/* one line per interrupt: who, when, what, and the node's own `condition' at that time */",
		"static void",
		"nlkf_say (const char* ndname, const char* myname, const char* what)",
		"\t{",
		"\tint\t\tcond = -9, itype, code = -1, strm = -1, stat = -1;",
		"\tObjid\tnd = op_topo_parent (op_id_self ());",
		"\top_ima_obj_attr_get (nd, \"condition\", &cond);",
		"\titype = (int) op_intrpt_type ();",
		"\tif (itype == OPC_INTRPT_SELF || itype == OPC_INTRPT_REMOTE) code = op_intrpt_code ();",
		"\tif (itype == OPC_INTRPT_STRM) strm = op_intrpt_strm ();",
		"\tif (itype == OPC_INTRPT_STAT) stat = op_intrpt_stat ();",
		"\tprintf (\"NLKF %s node=%s module=%s t=%.17g type=%d code=%d strm=%d stat=%d cond=%d\\n\",",
		"\t\twhat, ndname, myname, op_sim_time (), itype, code, strm, stat, cond);",
		"\t}",
		"/* an ethernet_v2 frame out of `mac' output stream `strm' (2 feeds hub_tx0 channel 0) */",
		"static void",
		"nlkf_send (const char* ndname, int strm)",
		"\t{",
		"\tPacket*\tpk = op_pk_create_fmt (\"ethernet_v2\");",
		"\tprintf (\"NLKF SEND node=%s t=%.17g strm=%d pkid=%d\\n\", ndname, op_sim_time (), strm, (int) op_pk_id (pk));",
		"\top_pk_send (pk, strm);",
		"\t}",
		"/* what waits on each input stream, unread (op_strm_pksize), after the recovery */",
		"static void",
		"nlkf_queued (const char* ndname, const char* myname, Objid me)",
		"\t{",
		"\tint\ti, n, idx;",
		"\tObjid\ts;",
		"\t/* only the streams that exist: an index with no stream is an error of its own */",
		"\tn = op_topo_assoc_count (me, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM);",
		"\tprintf (\"NLKF QUEUED node=%s module=%s t=%.17g instreams=%d :\", ndname, myname, op_sim_time (), n);",
		"\tfor (i = 0; i < n; i++)",
		"\t\t{",
		"\t\ts = op_topo_assoc (me, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, i);",
		"\t\tidx = -1; op_ima_obj_attr_get (s, \"dest stream\", &idx);",
		"\t\tif (idx >= 0) printf (\" [%d]=%d\", idx, op_strm_pksize (idx));",
		"\t\t}",
		"\tprintf (\"\\n\");",
		"\t}",
		PRGC_NIL);
	code = (Prg_List *) prg_list_create ();
	prg_list_strings_append (code,
		"me = op_id_self (); nd = op_topo_parent (me);",
		"myname[0] = '\\0'; ndname[0] = '\\0';",
		"op_ima_obj_attr_get (me, \"name\", myname);",
		"op_ima_obj_attr_get (nd, \"name\", ndname);",
		"nlkf_say (ndname, myname, \"INIT\");",
		"if (strcmp (ndname, \"s0\") == 0 && strcmp (myname, \"mac\") == 0)",
		"\t{",
		"\t/* the failure and the recovery of s1, as oms_failrec writes them (Node Only) */",
		"\top_intrpt_schedule_self (1.0, 10); op_intrpt_schedule_self (2.0, 20);",
		"\t/* frames to s1 over the link: before, during, after */",
		"\top_intrpt_schedule_self (0.5, 30); op_intrpt_schedule_self (1.45, 30); op_intrpt_schedule_self (2.5, 30);",
		"\t/* a remote interrupt to s1.mac, scheduled now: during and after */",
		"\tpeer = nlkf_peer_mac (me);",
		"\top_intrpt_schedule_remote (1.3, 300, peer); op_intrpt_schedule_remote (2.6, 301, peer);",
		"\t/* a forced remote interrupt, during */",
		"\top_intrpt_schedule_self (1.6, 40);",
		"\t}",
		"if (strcmp (ndname, \"s1\") == 0 && strcmp (myname, \"mac\") == 0)",
		"\t{",
		"\t/* its own timers, scheduled before the failure: during, and after */",
		"\top_intrpt_schedule_self (1.25, 125); op_intrpt_schedule_self (1.5, 150);",
		"\top_intrpt_schedule_self (2.1, 210); op_intrpt_schedule_self (2.5, 250);",
		"\t}",
		"if (strcmp (ndname, \"s1\") == 0 && strcmp (myname, \"bursty_gen\") == 0)",
		"\t{",
		"\t/* a packet on a stream inside s1, to eth_mac_intf: arriving during, and after */",
		"\top_pk_send_delayed (op_pk_create (64), 0, 1.4);",
		"\top_pk_send_delayed (op_pk_create (64), 0, 2.4);",
		"\t}",
		"if (strcmp (ndname, \"s1\") == 0 && strcmp (myname, \"eth_mac_intf\") == 0)",
		"\top_intrpt_schedule_self (2.1, 210);",
		"fflush (stdout);",
		PRGC_NIL);
	xcode = (Prg_List *) prg_list_create ();
	prg_list_strings_append (xcode,
		"me = op_id_self (); nd = op_topo_parent (me);",
		"myname[0] = '\\0'; ndname[0] = '\\0';",
		"op_ima_obj_attr_get (me, \"name\", myname);",
		"op_ima_obj_attr_get (nd, \"name\", ndname);",
		"if (++nlkf_guard > 4000)",
		"\t{ printf (\"NLKF GUARD tripped\\n\"); fflush (stdout); op_sim_end (\"nlkf guard\", \"\", \"\", \"\"); }",
		"itype = (int) op_intrpt_type ();",
		"icode = (itype == OPC_INTRPT_SELF || itype == OPC_INTRPT_REMOTE) ? op_intrpt_code () : -1;",
		"if (itype == OPC_INTRPT_STRM)",
		"\t{",
		"\tnlkf_say (ndname, myname, \"STRM\");",
		"\tpk = op_pk_get (op_intrpt_strm ());",
		"\tif (pk != OPC_NIL) { printf (\"NLKF GOT node=%s module=%s t=%.17g pkid=%d\\n\", ndname, myname, op_sim_time (), (int) op_pk_id (pk)); op_pk_destroy (pk); }",
		"\t}",
		"else if (itype == OPC_INTRPT_STAT)",
		"\t{",
		"\tnlkf_say (ndname, myname, \"STAT\");",
		"\tprintf (\"NLKF LEVEL node=%s module=%s t=%.17g instat=%d level=%.17g\\n\", ndname, myname, op_sim_time (), op_intrpt_stat (), op_stat_local_read (op_intrpt_stat ()));",
		"\t}",
		"else if (itype == OPC_INTRPT_SELF)",
		"\t{",
		"\tnlkf_say (ndname, myname, \"SELF\");",
		"\tif (strcmp (ndname, \"s0\") == 0 && icode == 10) { printf (\"NLKF FAIL s1 t=%.17g\\n\", op_sim_time ()); op_ima_obj_attr_set (op_topo_parent (nlkf_peer_mac (me)), \"condition\", OPC_BOOLINT_DISABLED); }",
		"\tif (strcmp (ndname, \"s0\") == 0 && icode == 20) { printf (\"NLKF RECOVER s1 t=%.17g\\n\", op_sim_time ()); op_ima_obj_attr_set (op_topo_parent (nlkf_peer_mac (me)), \"condition\", OPC_BOOLINT_ENABLED); }",
		"\tif (strcmp (ndname, \"s0\") == 0 && icode == 30) nlkf_send (ndname, 2);",
		"\tif (strcmp (ndname, \"s0\") == 0 && icode == 40) { printf (\"NLKF FORCE s1.mac t=%.17g\\n\", op_sim_time ()); op_intrpt_force_remote (400, nlkf_peer_mac (me)); }",
		"\tif (strcmp (ndname, \"s1\") == 0 && strcmp (myname, \"mac\") == 0 && (icode == 125 || icode == 250)) nlkf_send (ndname, 2);",
		"\tif (strcmp (ndname, \"s1\") == 0 && icode == 210) nlkf_queued (ndname, myname, me);",
		"\t}",
		"else if (itype == OPC_INTRPT_REMOTE)",
		"\tnlkf_say (ndname, myname, \"REMOTE\");",
		"else",
		"\tnlkf_say (ndname, myname, \"OTHER\");",
		"fflush (stdout);",
		PRGC_NIL);
	ef  = (Prg_List *) prg_list_create ();
	db  = (Prg_List *) prg_list_create ();
	tb  = (Prg_List *) prg_list_create ();
	cp  = (Prg_List *) prg_list_create ();
	mc  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (mc, "netlab node-failure interrupt probe (K154).  Not a model: a measurement harness.", PRGC_NIL);
	pf  = (Prg_List *) prg_list_create ();
	od  = (Prg_List *) prg_list_create ();
	odd = (Prg_List *) prg_list_create ();

	init = Ema_Object_Create (m, OBJ_PR_STATE);
	Ema_Object_Attr_Set (m, init,
		"name",			COMP_CONTENTS,	"INIT",
		"Enter Execs",	COMP_CONTENTS,	code,
		"status",		COMP_TOGGLE,	EMAC_ENABLED,	/* forced (measured, NLFDmk.em.c) */
		"position",		COMP_CONTENTS,	pr_position (m, 100.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: INIT state failed: %s\n", EmaS_Error_Condition);
	idle = Ema_Object_Create (m, OBJ_PR_STATE);
	Ema_Object_Attr_Set (m, idle,
		"name",			COMP_CONTENTS,	"IDLE",
		"Exit Execs",	COMP_CONTENTS,	xcode,
		"status",		COMP_TOGGLE,	EMAC_DISABLED,	/* unforced */
		"position",		COMP_CONTENTS,	pr_position (m, 300.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_DISABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: IDLE state failed: %s\n", EmaS_Error_Condition);
	tr = Ema_Object_Create (m, OBJ_PR_TRANS);
	Ema_Object_Attr_Set (m, tr,
		"name",			COMP_CONTENTS,				"tr_0",
		"condition",	COMP_CONTENTS,				"",
		"condition",	COMP_INTENDED,				EMAC_DISABLED,
		"executive",	COMP_CONTENTS,				"",
		"executive",	COMP_INTENDED,				EMAC_DISABLED,
		"src state",	COMP_CONTENTS,				init,
		"dest state",	COMP_CONTENTS,				idle,
		"path",			COMP_ARRAY_CONTENTS (0),	pr_position (m, 100.0, 100.0),
		"path",			COMP_ARRAY_CONTENTS (1),	pr_position (m, 300.0, 100.0),
		"label pos",	COMP_CONTENTS,				pr_position (m, 200.0, 90.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: transition failed: %s\n", EmaS_Error_Condition);
	tr2 = Ema_Object_Create (m, OBJ_PR_TRANS);
	Ema_Object_Attr_Set (m, tr2,
		"name",			COMP_CONTENTS,				"tr_1",
		"condition",	COMP_CONTENTS,				"",
		"condition",	COMP_INTENDED,				EMAC_DISABLED,
		"executive",	COMP_CONTENTS,				"",
		"executive",	COMP_INTENDED,				EMAC_DISABLED,
		"src state",	COMP_CONTENTS,				idle,
		"dest state",	COMP_CONTENTS,				idle,
		"path",			COMP_ARRAY_CONTENTS (0),	pr_position (m, 300.0, 100.0),
		"path",			COMP_ARRAY_CONTENTS (1),	pr_position (m, 340.0, 60.0),
		"path",			COMP_ARRAY_CONTENTS (2),	pr_position (m, 300.0, 100.0),
		"label pos",	COMP_CONTENTS,				pr_position (m, 340.0, 50.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: self transition failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (m,
		"state vars",			COMP_CONTENTS,	sv,
		"temp vars",			COMP_CONTENTS,	tv,
		"header block",			COMP_CONTENTS,	hb,
		"function block",		COMP_CONTENTS,	fb,
		"diag block",			COMP_CONTENTS,	db,
		"termination block",	COMP_CONTENTS,	tb,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: code blocks failed: %s\n", EmaS_Error_Condition);
	Ema_Model_Attr_Set (m,
		"child processes",		COMP_CONTENTS,	cp,
		"model comments",		COMP_CONTENTS,	mc,
		"ext fileset",			COMP_CONTENTS,	ef,
		"packet formats",		COMP_CONTENTS,	pf,
		"simulation attributes",COMP_INTENDED,	EMAC_DISABLED,
		"ODB labels",			COMP_CONTENTS,	od,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: model attrs failed: %s\n", EmaS_Error_Condition);
	Ema_Model_Attr_Set (m,
		"ODB labels descriptions",			COMP_CONTENTS,	odd,
		"code language",					COMP_CONTENTS,	"C",
		"temp vars in diagnostic block",	COMP_TOGGLE,	EMAC_ENABLED,
		"temp vars in termination block",	COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: model attrs 2 failed: %s\n", EmaS_Error_Condition);
	if (Ema_Model_Write (m, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlkf: process write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlkf: wrote %s.pr.m\n", out_base);
	return 1;
	}

static int
replace_all (EmaT_Model_Id m, int obtype, const char* proc)
	{
	EmaT_Object_Id	mod;
	char			name [256];
	int				n, i, done = 0;

	n = 0;
	Ema_Model_Attr_Get (m, ATTR_EMA_NUM_OBJECTS, COMP_OBTYPE (obtype), &n, EMAC_EOL);
	for (i = 0; i < n; i++)
		{
		mod = Ema_Object_Nth (m, obtype, i);
		name[0] = '\0';
		Ema_Object_Attr_Get (m, mod, "name", COMP_CONTENTS, name, EMAC_EOL);
		Ema_Object_Attr_Set (m, mod, "process model", COMP_CONTENTS, (char *) proc, EMAC_EOL);
		if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
			printf ("nlkf: replacing the process of %s failed: %s\n", name, EmaS_Error_Condition);
		/* MEASURED 2026-12-22 (NLTRmk.em.c): a replaced module loses its begsim interrupt */
		Ema_Object_Attr_Set (m, mod, "begsim intrpt", COMP_TOGGLE, EMAC_ENABLED, EMAC_EOL);
		if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
			printf ("nlkf: begsim on %s failed: %s\n", name, EmaS_Error_Condition);
		else
			{
			printf ("nlkf: %s now runs %s\n", name, proc);
			++done;
			}
		}
	return done;
	}

/* ------------------------------------- the station: ethernet_station_adv, every process ours */

static int
write_station_node (const char* base, const char* proc)
	{
	EmaT_Model_Id	m;
	int				n;

	m = Ema_Model_Read (MOD_NODE, "ethernet_station_adv");
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlkf: cannot read node model 'ethernet_station_adv': %s\n", EmaS_Error_Condition);
		return 0;
		}
	n = replace_all (m, OBJ_ND_PROCESSOR, proc) + replace_all (m, OBJ_ND_QUEUE, proc);
	if (n != 4)
		printf ("nlkf: expected 4 modules (bursty_gen, eth_mac_intf, sink, mac), replaced %d\n", n);
	if (Ema_Model_Write (m, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlkf: write of %s failed: %s\n", base, EmaS_Error_Condition);
		return 0;
		}
	printf ("nlkf: wrote %s.nd.m\n", base);
	return 1;
	}

/* ------------------------------------------------------------------ the network */

int
main (int argc, char* argv [])
	{
	EmaT_Object_Id	top, topview, seg, segview, node [2], lk;
	char			base [64], proc [80], nodem [80], name [32];
	int				i;
	Prg_List		*e1, *e2, *e3;

	if (argc < 2)
		{
		printf ("usage: NLKFmk.dev32.i0.em.x <base>\n");
		return 1;
		}
	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);
	strcpy (base, argv [1]);
	sprintf (proc, "%sP", base);
	sprintf (nodem, "%sN", base);
	if (!write_process (proc)) return 1;
	if (!write_station_node (nodem, proc)) return 1;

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
	seg		= Ema_Object_Create (M, OBJ_NT_SUBNET_FIX);
	segview	= Ema_Object_Create (M, OBJ_NT_SUBNET_VIEW);
	Ema_Object_Attr_Set (M, seg,
		"name",			COMP_CONTENTS,				"seg",
		"x position",	COMP_CONTENTS,				(double) 0,
		"y position",	COMP_CONTENTS,				(double) 0,
		"x span",		COMP_CONTENTS,				(double) 0.01,
		"y span",		COMP_CONTENTS,				(double) 0.01,
		"subnet",		COMP_CONTENTS,				top,
		"view stack",	COMP_ARRAY_CONTENTS (0),	segview,
		"grid unit",	COMP_CONTENTS,				OPC_GRID_UNIT_METER,
		EMAC_EOL);

	for (i = 0; i < 2; i++)
		{
		sprintf (name, "s%d", i);
		node [i] = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);
		Ema_Object_Attr_Set (M, node [i],
			"name",			COMP_CONTENTS,	name,
			"model",		COMP_CONTENTS,	nodem,
			"x position",	COMP_CONTENTS,	(double) (10 * i),
			"y position",	COMP_CONTENTS,	(double) 0,
			"subnet",		COMP_CONTENTS,	seg,
			EMAC_EOL);
		if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
			printf ("nlkf: node %s failed: %s\n", name, EmaS_Error_Condition);
		}

	/* One duplex link, channel 0 of each end, with the kernel's default point-to-point stages
	 * named explicitly, so that the ecc stage is dpt_ecc (ND_FAIL, dpt_ecc.ps.c:31-33). */
	lk = Ema_Object_Create (M, OBJ_NT_PTDUP_LINK);
	Ema_Object_Attr_Set (M, lk,
		"name",			COMP_CONTENTS,	"s0 <-> s1",
		"model",		COMP_CONTENTS,	"100BaseT",
		EMAC_EOL);
	Ema_Object_Attr_Set (M, lk, "transmitter a", COMP_CONTENTS, "s0.hub_tx0", EMAC_EOL);
	Ema_Object_Attr_Set (M, lk, "transmitter b", COMP_CONTENTS, "s1.hub_tx0", EMAC_EOL);
	Ema_Object_Attr_Set (M, lk, "receiver a", COMP_CONTENTS, "s0.hub_rx0", EMAC_EOL);
	Ema_Object_Attr_Set (M, lk, "receiver b", COMP_CONTENTS, "s1.hub_rx0", EMAC_EOL);
	Ema_Object_Attr_Set (M, lk,
		"data rate",		COMP_CONTENTS,				(double) 100000000,
		"packet formats",	COMP_CONTENTS,				"ethernet_v2",
		"delay",			COMP_CONTENTS,				(double) 1e-6,
		"txdel model",		COMP_CONTENTS,				"dpt_txdel",
		"propdel model",	COMP_CONTENTS,				"dpt_propdel",
		"error model",		COMP_CONTENTS,				"dpt_error",
		"ecc model",		COMP_CONTENTS,				"dpt_ecc",
		"site a",			COMP_CONTENTS,				node [0],
		"site b",			COMP_CONTENTS,				node [1],
		"subnet",			COMP_CONTENTS,				seg,
		"path",				COMP_ARRAY_CONTENTS (0),	nt_position (0.0, 0.0),
		"path",				COMP_ARRAY_CONTENTS (1),	nt_position (10.0, 0.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: link failed: %s\n", EmaS_Error_Condition);

	e1 = (Prg_List *) prg_list_create ();
	e2 = (Prg_List *) prg_list_create ();
	e3 = (Prg_List *) prg_list_create ();
	Ema_Model_Attr_Set (M,
		"ext fileset",		COMP_CONTENTS,	e1,
		"keywords list",	COMP_CONTENTS,	e2,
		"view subnet",		COMP_CONTENTS,	seg,
		"view index list",	COMP_CONTENTS,	e3,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlkf: network attrs failed: %s\n", EmaS_Error_Condition);
	if (Ema_Model_Write (M, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlkf: network write failed: %s\n", EmaS_Error_Condition);
		return 1;
		}
	printf ("nlkf: wrote network '%s'\n", base);
	return 0;
	}
