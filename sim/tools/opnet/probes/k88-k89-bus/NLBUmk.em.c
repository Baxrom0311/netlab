/* NLBUmk.em.c - builds the bus-object and input-statistic probe for NetLab.
 *
 * PROVENANCE: ours (written for netlab findings K88 and K89).  The EMA scaffolding -- the
 * two-state process, the network, the subnet in metres -- is copied from
 * ~/netlab-oracles/opnet/ema/src/NLTRmk.em.c, NLFDmk.em.c and nlcoax.em.c, also ours.
 *
 * Questions, each printed on a line that starts "NLBU":
 *   K88  the object model of a bus.  Node model NLBU0N is the library's ethcoax_station_adv
 *        with every processor and queue given process NLBU0P.  Three nodes s0, s1, s2 on one
 *        eth_coax bus `coax'; s0 and s1 tapped with transmitter and receiver, s2 with its
 *        receiver only; the taps created s1 first, then s0, then s2.  At t = 0.5 the module
 *        `mac' of every node prints op_topo_parent of its transceivers, their `channel'
 *        compounds and the channels under them, and op_topo_assoc in OUT, IN and THROUGH
 *        against the bus, tap, transceiver, node and meta types; s0's also walks the bus and
 *        the taps, and op_topo_connect_count between every pair of {s0, s1, s2, coax}.
 *   K89  the value of an input statistic.  `mac' registers `Ethcoax.Frame Waiting', which the
 *        node model wires to `defer' instat 0 (and `defer' reads instat 1, the bus receiver's
 *        busy wire, and instat 7, which has no wire).  `defer' prints op_stat_local_read at
 *        begsim, before anything is written; then `mac' writes 1, 0 at t = 1, 2; `defer'
 *        disables its statistic interrupt 0 at 2.5; `mac' writes 1 at 3.0 and 0 at 3.2;
 *        `defer' reads at 3.1 and 3.5, re-enables at 4.0; `mac' writes 1, 0 at 5.0, 5.5.
 *        Every statistic interrupt either module receives is printed with the level it reads.
 *
 * usage: NLBUmk.dev32.i0.em.x <base>        writes <base>P.pr.m, <base>N.nd.m, <base>.nt.m
 *        op_runsim -net_name <base> -duration 7 -seed 11 -noprompt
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
	EmaT_Object_Id	init, idle, tr, tr2, st0, st1;
	Prg_List		*sd0, *sd1;
	Prg_List		*sv, *tv, *hb, *fb, *db, *tb, *cp, *mc, *ef, *pf, *od, *odd, *code, *xcode;

	m = Ema_Model_Create (MOD_PROCESS);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlbu: cannot create a process model: %s\n", EmaS_Error_Condition);
		return 0;
		}
	sv = (Prg_List *) prg_list_create ();
	tv = (Prg_List *) prg_list_create ();
	prg_list_strings_append (tv,
		"int\t\t\titype, icode, role, idx;",
		"char\t\t\tmyname [128];",
		"char\t\t\tndname [128];",
		"Objid\t\t\tme, nd;",
		PRGC_NIL);
	hb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (hb,
		"#include <stdio.h>",
		"#include <string.h>",
		"static int\t\tnlbu_guard;",
		"static Objid\tnlbu_ids [16];",
		"static Stathandle\tnlbu_h [16];",
		"static int\t\tnlbu_n;",
		"static const char* nlbu_name (Objid o, char* buf);",
		"static void nlbu_assoc (Objid o, const char* what, int dir, int type, const char* tname);",
		"static void nlbu_all (Objid o, const char* what);",
		"static void nlbu_walk (Objid me, const char* ndname);",
		"static int nlbu_role (const char* myname);",
		"static void nlbu_read (const char* ndname, const char* when);",
		PRGC_NIL);
	fb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (fb,
		"static const char*",
		"nlbu_name (Objid o, char* buf)",
		"\t{",
		"\tchar\tn [128], pn [128];",
		"\tObjid\tp;",
		"\tn [0] = '\\0'; pn [0] = '\\0';",
		"\tif (o == OPC_OBJID_INVALID) { strcpy (buf, \"INVALID\"); return buf; }",
		"\top_ima_obj_attr_get (o, \"name\", n);",
		"\tp = op_topo_parent (o);",
		"\tif (p != OPC_OBJID_INVALID && p != OPC_OBJID_NULL) op_ima_obj_attr_get (p, \"name\", pn);",
		"\tsprintf (buf, \"%d:%s.%s(type %d, parent %d)\", (int) o, pn, n, (int) op_id_to_type (o), (int) p);",
		"\treturn buf;",
		"\t}",
		"static void",
		"nlbu_assoc (Objid o, const char* what, int dir, int type, const char* tname)",
		"\t{",
		"\tint\t\tn, i;",
		"\tchar\tb1 [300], b2 [300];",
		"\tn = op_topo_assoc_count (o, dir, type);",
		"\tprintf (\"NLBU ASSOC from=%s(%s) dir=%s type=%s count=%d :\", what, nlbu_name (o, b1),",
		"\t\tdir == OPC_TOPO_ASSOC_IN ? \"IN\" : (dir == OPC_TOPO_ASSOC_OUT ? \"OUT\" : \"THROUGH\"), tname, n);",
		"\tfor (i = 0; i < n; i++) printf (\" [%d]=%s\", i, nlbu_name (op_topo_assoc (o, dir, type, i), b2));",
		"\tprintf (\"\\n\");",
		"\t}",
		"static void",
		"nlbu_all (Objid o, const char* what)",
		"\t{",
		"\tint\t\td, dirs [3];",
		"\tdirs [0] = OPC_TOPO_ASSOC_OUT; dirs [1] = OPC_TOPO_ASSOC_IN; dirs [2] = OPC_TOPO_ASSOC_THROUGH;",
		"\tif (o == OPC_OBJID_INVALID) { printf (\"NLBU ASSOC from=%s INVALID\\n\", what); return; }",
		"\tfor (d = 0; d < 3; d++)",
		"\t\t{",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_BUTX, \"BUTX\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_BURX, \"BURX\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_BUTXCH, \"BUTXCH\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_BURXCH, \"BURXCH\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_LKBUS, \"LKBUS\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_LKTAP, \"LKTAP\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJMTYPE_LINK, \"MTYPE_LINK\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_NDFIX, \"NDFIX\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJMTYPE_NODE, \"MTYPE_NODE\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_STRM, \"STRM\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJTYPE_STATWIRE, \"STATWIRE\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJMTYPE_XMIT, \"MTYPE_XMIT\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJMTYPE_RECV, \"MTYPE_RECV\");",
		"\t\tnlbu_assoc (o, what, dirs [d], OPC_OBJMTYPE_MODULE, \"MTYPE_MODULE\");",
		"\t\t}",
		"\t}",
		"static void",
		"nlbu_walk (Objid me, const char* ndname)",
		"\t{",
		"\tObjid\tnd, sub, tx, rx, comp, ch, bus, tap, ends [4], w;",
		"\tchar\tb [300];",
		"\tint\t\ti, j, n, r, f;",
		"\tconst char* en [4];",
		"\tnd = op_topo_parent (me); sub = op_topo_parent (nd);",
		"\tprintf (\"NLBU NODE %s parent=%s\\n\", nlbu_name (nd, b), nlbu_name (sub, b + 150));",
		"\ttx = op_topo_child_count (nd, OPC_OBJTYPE_BUTX) > 0 ? op_topo_child (nd, OPC_OBJTYPE_BUTX, 0) : OPC_OBJID_INVALID;",
		"\trx = op_topo_child_count (nd, OPC_OBJTYPE_BURX) > 0 ? op_topo_child (nd, OPC_OBJTYPE_BURX, 0) : OPC_OBJID_INVALID;",
		"\tprintf (\"NLBU TRX node=%s tx=%s\\n\", ndname, nlbu_name (tx, b));",
		"\tprintf (\"NLBU TRX node=%s rx=%s\\n\", ndname, nlbu_name (rx, b));",
		"\tif (tx != OPC_OBJID_INVALID)",
		"\t\t{",
		"\t\tcomp = OPC_OBJID_INVALID; op_ima_obj_attr_get (tx, \"channel\", &comp);",
		"\t\tn = op_topo_child_count (comp, OPC_OBJTYPE_BUTXCH);",
		"\t\tch = n > 0 ? op_topo_child (comp, OPC_OBJTYPE_BUTXCH, 0) : OPC_OBJID_INVALID;",
		"\t\tprintf (\"NLBU CHAN node=%s tx comp=%s BUTXCH count=%d\", ndname, nlbu_name (comp, b), n);",
		"\t\tprintf (\" ch0=%s\\n\", nlbu_name (ch, b));",
		"\t\t}",
		"\tif (rx != OPC_OBJID_INVALID)",
		"\t\t{",
		"\t\tcomp = OPC_OBJID_INVALID; op_ima_obj_attr_get (rx, \"channel\", &comp);",
		"\t\tn = op_topo_child_count (comp, OPC_OBJTYPE_BURXCH);",
		"\t\tch = n > 0 ? op_topo_child (comp, OPC_OBJTYPE_BURXCH, 0) : OPC_OBJID_INVALID;",
		"\t\tprintf (\"NLBU CHAN node=%s rx comp=%s BURXCH count=%d\", ndname, nlbu_name (comp, b), n);",
		"\t\tprintf (\" ch0=%s\\n\", nlbu_name (ch, b));",
		"\t\t}",
		"\tnlbu_all (me, \"mac\");",
		"\tnlbu_all (tx, \"tx\");",
		"\tnlbu_all (rx, \"rx\");",
		"\tnlbu_all (nd, \"node\");",
		"\t/* the wires that leave this module, and their triggers */",
		"\tn = op_topo_assoc_count (me, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STATWIRE);",
		"\tfor (i = 0; i < n; i++)",
		"\t\t{",
		"\t\tw = op_topo_assoc (me, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STATWIRE, i);",
		"\t\tr = -9; f = -9;",
		"\t\top_ima_obj_attr_get (w, \"rising edge trigger\", &r);",
		"\t\top_ima_obj_attr_get (w, \"falling edge trigger\", &f);",
		"\t\tprintf (\"NLBU WIRE node=%s %s rising=%d falling=%d\\n\", ndname, nlbu_name (w, b), r, f);",
		"\t\t}",
		"\tif (strcmp (ndname, \"s0\") != 0) return;",
		"\tbus = op_topo_assoc_count (tx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKBUS) > 0 ? op_topo_assoc (tx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKBUS, 0) : OPC_OBJID_INVALID;",
		"\tprintf (\"NLBU BUS %s\\n\", nlbu_name (bus, b));",
		"\tnlbu_all (bus, \"bus\");",
		"\tn = op_topo_child_count (sub, OPC_OBJTYPE_LKTAP);",
		"\tprintf (\"NLBU TAPS in subnet: %d\\n\", n);",
		"\tfor (i = 0; i < n; i++)",
		"\t\t{",
		"\t\ttap = op_topo_child (sub, OPC_OBJTYPE_LKTAP, i);",
		"\t\tprintf (\"NLBU TAP [%d]=%s\\n\", i, nlbu_name (tap, b));",
		"\t\tnlbu_all (tap, \"tap\");",
		"\t\t}",
		"\tprintf (\"NLBU BUSES in subnet: %d\\n\", op_topo_child_count (sub, OPC_OBJTYPE_LKBUS));",
		"\tends [0] = op_id_from_name (sub, OPC_OBJTYPE_NDFIX, \"s0\"); en [0] = \"s0\";",
		"\tends [1] = op_id_from_name (sub, OPC_OBJTYPE_NDFIX, \"s1\"); en [1] = \"s1\";",
		"\tends [2] = op_id_from_name (sub, OPC_OBJTYPE_NDFIX, \"s2\"); en [2] = \"s2\";",
		"\tends [3] = bus; en [3] = \"coax\";",
		"\tfor (i = 0; i < 4; i++)",
		"\t\tfor (j = 0; j < 4; j++)",
		"\t\t\t{",
		"\t\t\tif (i == j) continue;",
		"\t\t\tprintf (\"NLBU CONNECT %s -> %s LINK=%d LKTAP=%d LKBUS=%d\\n\", en [i], en [j],",
		"\t\t\t\top_topo_connect_count (ends [i], ends [j], OPC_OBJMTYPE_LINK),",
		"\t\t\t\top_topo_connect_count (ends [i], ends [j], OPC_OBJTYPE_LKTAP),",
		"\t\t\t\top_topo_connect_count (ends [i], ends [j], OPC_OBJTYPE_LKBUS));",
		"\t\t\t}",
		"\tprintf (\"NLBU CONNECT tx(s0) -> coax LKTAP=%d LINK=%d ; coax -> rx(s0) LKTAP=%d LINK=%d ; rx(s0) -> coax LKTAP=%d ; coax -> tx(s0) LKTAP=%d\\n\",",
		"\t\top_topo_connect_count (tx, bus, OPC_OBJTYPE_LKTAP), op_topo_connect_count (tx, bus, OPC_OBJMTYPE_LINK),",
		"\t\top_topo_connect_count (bus, rx, OPC_OBJTYPE_LKTAP), op_topo_connect_count (bus, rx, OPC_OBJMTYPE_LINK),",
		"\t\top_topo_connect_count (rx, bus, OPC_OBJTYPE_LKTAP), op_topo_connect_count (bus, tx, OPC_OBJTYPE_LKTAP));",
		"\tif (op_topo_connect_count (tx, bus, OPC_OBJTYPE_LKTAP) > 0)",
		"\t\tprintf (\"NLBU CONNECT0 tx(s0) -> coax LKTAP [0]=%s\\n\", nlbu_name (op_topo_connect (tx, bus, OPC_OBJTYPE_LKTAP, 0), b));",
		"\tif (op_topo_connect_count (bus, rx, OPC_OBJTYPE_LKTAP) > 0)",
		"\t\tprintf (\"NLBU CONNECT0 coax -> rx(s0) LKTAP [0]=%s\\n\", nlbu_name (op_topo_connect (bus, rx, OPC_OBJTYPE_LKTAP, 0), b));",
		"\tif (op_topo_connect_count (ends [0], ends [1], OPC_OBJMTYPE_LINK) > 0)",
		"\t\tprintf (\"NLBU CONNECT0 s0 -> s1 LINK [0]=%s\\n\", nlbu_name (op_topo_connect (ends [0], ends [1], OPC_OBJMTYPE_LINK, 0), b));",
		"\t}",
		"static int",
		"nlbu_role (const char* myname)",
		"\t{",
		"\tif (strcmp (myname, \"mac\") == 0) return 1;",
		"\tif (strcmp (myname, \"defer\") == 0) return 2;",
		"\treturn 0;",
		"\t}",
		"static void",
		"nlbu_read (const char* ndname, const char* when)",
		"\t{",
		"\tprintf (\"NLBU K89 node=%s %s t=%.17g instat0=%.17g instat1=%.17g instat7=%.17g (OPC_DBL_INVALID=%.17g)\\n\",",
		"\t\tndname, when, op_sim_time (), op_stat_local_read (0), op_stat_local_read (1), op_stat_local_read (7), OPC_DBL_INVALID);",
		"\t}",
		PRGC_NIL);

	code = (Prg_List *) prg_list_create ();
	prg_list_strings_append (code,
		"me = op_id_self (); nd = op_topo_parent (me);",
		"myname[0] = '\\0'; ndname[0] = '\\0';",
		"op_ima_obj_attr_get (me, \"name\", myname);",
		"op_ima_obj_attr_get (nd, \"name\", ndname);",
		"role = nlbu_role (myname);",
		"printf (\"NLBU INIT node=%s module=%s self=%d node_id=%d role=%d t=%.17g\\n\", ndname, myname, (int) me, (int) nd, role, op_sim_time ());",
		"if (role == 1)",
		"\t{",
		"\tif (nlbu_n < 16) { nlbu_ids [nlbu_n] = me; nlbu_h [nlbu_n] = op_stat_reg (\"Ethcoax.Frame Waiting\", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL); nlbu_n++; }",
		"\top_intrpt_schedule_self (0.5, 5);",
		"\top_intrpt_schedule_self (1.0, 101); op_intrpt_schedule_self (2.0, 100);",
		"\top_intrpt_schedule_self (3.0, 101); op_intrpt_schedule_self (3.2, 100);",
		"\top_intrpt_schedule_self (5.0, 101); op_intrpt_schedule_self (5.5, 100);",
		"\t}",
		"if (role == 2)",
		"\t{",
		"\tnlbu_read (ndname, \"begsim, nothing written\");",
		"\top_intrpt_schedule_self (1.5, 15); op_intrpt_schedule_self (2.5, 25);",
		"\top_intrpt_schedule_self (3.1, 31); op_intrpt_schedule_self (3.5, 35);",
		"\top_intrpt_schedule_self (4.0, 40); op_intrpt_schedule_self (6.0, 60);",
		"\t}",
		"fflush (stdout);",
		PRGC_NIL);
	xcode = (Prg_List *) prg_list_create ();
	prg_list_strings_append (xcode,
		"me = op_id_self (); nd = op_topo_parent (me);",
		"myname[0] = '\\0'; ndname[0] = '\\0';",
		"op_ima_obj_attr_get (me, \"name\", myname);",
		"op_ima_obj_attr_get (nd, \"name\", ndname);",
		"role = nlbu_role (myname);",
		"if (++nlbu_guard > 4000)",
		"\t{ printf (\"NLBU GUARD tripped\\n\"); fflush (stdout); op_sim_end (\"nlbu guard\", \"\", \"\", \"\"); }",
		"itype = (int) op_intrpt_type ();",
		"icode = (itype == OPC_INTRPT_SELF) ? op_intrpt_code () : -1;",
		"if (itype == OPC_INTRPT_STAT)",
		"\t{",
		"\tidx = op_intrpt_stat ();",
		"\tprintf (\"NLBU STATINTR node=%s module=%s t=%.17g instat=%d level=%.17g\\n\", ndname, myname, op_sim_time (), idx, op_stat_local_read (idx));",
		"\t}",
		"else if (itype == OPC_INTRPT_STRM)",
		"\top_pk_destroy (op_pk_get (op_intrpt_strm ()));",
		"else if (itype == OPC_INTRPT_SELF && role == 1)",
		"\t{",
		"\tif (icode == 5) nlbu_walk (me, ndname);",
		"\tif (icode == 100 || icode == 101)",
		"\t\t{",
		"\t\tfor (idx = 0; idx < nlbu_n; idx++)",
		"\t\t\tif (nlbu_ids [idx] == me)",
		"\t\t\t\top_stat_write (nlbu_h [idx], (double) (icode - 100));",
		"\t\tprintf (\"NLBU WRITE node=%s t=%.17g value=%d\\n\", ndname, op_sim_time (), icode - 100);",
		"\t\t}",
		"\t}",
		"else if (itype == OPC_INTRPT_SELF && role == 2)",
		"\t{",
		"\tif (icode == 25) { op_intrpt_disable (OPC_INTRPT_STAT, 0, OPC_FALSE); printf (\"NLBU DISABLE node=%s t=%.17g instat 0\\n\", ndname, op_sim_time ()); }",
		"\tif (icode == 40) { op_intrpt_enable (OPC_INTRPT_STAT, 0); printf (\"NLBU ENABLE node=%s t=%.17g instat 0\\n\", ndname, op_sim_time ()); }",
		"\tnlbu_read (ndname, \"self\");",
		"\t}",
		"else",
		"\tprintf (\"NLBU OTHER node=%s module=%s type=%d t=%.17g\\n\", ndname, myname, itype, op_sim_time ());",
		"fflush (stdout);",
		PRGC_NIL);
	ef  = (Prg_List *) prg_list_create ();
	db  = (Prg_List *) prg_list_create ();
	tb  = (Prg_List *) prg_list_create ();
	cp  = (Prg_List *) prg_list_create ();
	mc  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (mc, "netlab bus-object / input-statistic probe.  Not a model: a measurement harness.", PRGC_NIL);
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
		printf ("nlbu: INIT state failed: %s\n", EmaS_Error_Condition);
	idle = Ema_Object_Create (m, OBJ_PR_STATE);
	Ema_Object_Attr_Set (m, idle,
		"name",			COMP_CONTENTS,	"IDLE",
		"Exit Execs",	COMP_CONTENTS,	xcode,
		"status",		COMP_TOGGLE,	EMAC_DISABLED,	/* unforced */
		"position",		COMP_CONTENTS,	pr_position (m, 300.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_DISABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlbu: IDLE state failed: %s\n", EmaS_Error_Condition);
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
		printf ("nlbu: transition failed: %s\n", EmaS_Error_Condition);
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
		printf ("nlbu: self transition failed: %s\n", EmaS_Error_Condition);

	/* the two local statistics the node model's wires name (`Ethcoax.Frame Waiting' out of
	 * `mac', `Ethcoax.Deference Variable' out of `defer'), declared as eth_mac_v2.pr.m and
	 * eth_defer_v2.pr.m declare them; only the first is ever registered */
	sd0 = (Prg_List *) prg_list_create ();
	prg_list_strings_append (sd0, "netlab probe: the MAC's frame-waiting level", PRGC_NIL);
	sd1 = (Prg_List *) prg_list_create ();
	prg_list_strings_append (sd1, "netlab probe: declared, never registered", PRGC_NIL);
	st0 = Ema_Object_Create (m, OBJ_PR_STAT_DESC);
	Ema_Object_Attr_Set (m, st0,
		"name",			COMP_CONTENTS,	"Frame Waiting",
		"description",	COMP_CONTENTS,	sd0,
		"group name",	COMP_CONTENTS,	"Ethcoax",
		"capture mode",	COMP_CONTENTS,	"normal",
		"display mode",	COMP_CONTENTS,	"linear",
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlbu: stat desc 0 failed: %s\n", EmaS_Error_Condition);
	st1 = Ema_Object_Create (m, OBJ_PR_STAT_DESC);
	Ema_Object_Attr_Set (m, st1,
		"name",			COMP_CONTENTS,	"Deference Variable",
		"description",	COMP_CONTENTS,	sd1,
		"group name",	COMP_CONTENTS,	"Ethcoax",
		"capture mode",	COMP_CONTENTS,	"normal",
		"display mode",	COMP_CONTENTS,	"linear",
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlbu: stat desc 1 failed: %s\n", EmaS_Error_Condition);
	Ema_Model_Attr_Set (m,
		"local stat descs",		COMP_ARRAY_CONTENTS (0),	st0,
		"local stat descs",		COMP_ARRAY_CONTENTS (1),	st1,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlbu: local stat descs failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (m,
		"state vars",			COMP_CONTENTS,	sv,
		"temp vars",			COMP_CONTENTS,	tv,
		"header block",			COMP_CONTENTS,	hb,
		"function block",		COMP_CONTENTS,	fb,
		"diag block",			COMP_CONTENTS,	db,
		"termination block",	COMP_CONTENTS,	tb,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlbu: code blocks failed: %s\n", EmaS_Error_Condition);
	Ema_Model_Attr_Set (m,
		"child processes",		COMP_CONTENTS,	cp,
		"model comments",		COMP_CONTENTS,	mc,
		"ext fileset",			COMP_CONTENTS,	ef,
		"packet formats",		COMP_CONTENTS,	pf,
		"simulation attributes",COMP_INTENDED,	EMAC_DISABLED,
		"ODB labels",			COMP_CONTENTS,	od,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlbu: model attrs failed: %s\n", EmaS_Error_Condition);
	Ema_Model_Attr_Set (m,
		"ODB labels descriptions",			COMP_CONTENTS,	odd,
		"code language",					COMP_CONTENTS,	"C",
		"temp vars in diagnostic block",	COMP_TOGGLE,	EMAC_ENABLED,
		"temp vars in termination block",	COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlbu: model attrs 2 failed: %s\n", EmaS_Error_Condition);
	if (Ema_Model_Write (m, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlbu: process write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlbu: wrote %s.pr.m\n", out_base);
	return 1;
	}

/* ------------------------------------- the station: ethcoax_station_adv, every process ours */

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
			printf ("nlbu: replacing the process of %s failed: %s\n", name, EmaS_Error_Condition);
		/* MEASURED 2026-12-22 (NLTRmk.em.c): a replaced module loses its begsim interrupt */
		Ema_Object_Attr_Set (m, mod, "begsim intrpt", COMP_TOGGLE, EMAC_ENABLED, EMAC_EOL);
		if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
			printf ("nlbu: begsim on %s failed: %s\n", name, EmaS_Error_Condition);
		else
			{
			printf ("nlbu: %s now runs %s\n", name, proc);
			++done;
			}
		}
	return done;
	}

static int
write_station_node (const char* base, const char* proc)
	{
	EmaT_Model_Id	m;
	int				n;

	m = Ema_Model_Read (MOD_NODE, "ethcoax_station_adv");
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlbu: cannot read node model 'ethcoax_station_adv': %s\n", EmaS_Error_Condition);
		return 0;
		}
	n = replace_all (m, OBJ_ND_PROCESSOR, proc) + replace_all (m, OBJ_ND_QUEUE, proc);
	if (n != 5)
		printf ("nlbu: expected 5 modules (bursty_gen, defer, eth_mac_intf, sink, mac), replaced %d\n", n);
	if (Ema_Model_Write (m, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlbu: write of %s failed: %s\n", base, EmaS_Error_Condition);
		return 0;
		}
	printf ("nlbu: wrote %s.nd.m\n", base);
	return 1;
	}

/* ------------------------------------------------------------------ the network */

int
main (int argc, char* argv [])
	{
	EmaT_Object_Id	top, topview, seg, segview, bus, node [3], tap;
	char			base [64], proc [80], nodem [80], name [32], hier [64];
	int				order [3] = {1, 0, 2}, k, i;
	Prg_List		*e1, *e2, *e3;

	if (argc < 2)
		{
		printf ("usage: NLBUmk.dev32.i0.em.x <base>\n");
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

	bus = Ema_Object_Create (M, OBJ_NT_BU_LINK);
	Ema_Object_Attr_Set (M, bus,
		"name",				COMP_CONTENTS,				"coax",
		"model",			COMP_CONTENTS,				"eth_coax",
		"data rate",		COMP_CONTENTS,				(double) 10000000,
		"packet formats",	COMP_CONTENTS,				"ethernet",
		"delay",			COMP_CONTENTS,				(double) 5e-9,
		"subnet",			COMP_CONTENTS,				seg,
		"path",				COMP_ARRAY_CONTENTS (0),	nt_position (-1.0, 0.0),
		"path",				COMP_ARRAY_CONTENTS (1),	nt_position (21.0, 0.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlbu: bus failed: %s\n", EmaS_Error_Condition);

	for (i = 0; i < 3; i++)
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
			printf ("nlbu: node %s failed: %s\n", name, EmaS_Error_Condition);
		}
	/* the taps: s1's first, then s0's, then s2's, which has no transmitter */
	for (k = 0; k < 3; k++)
		{
		i = order [k];
		sprintf (name, "tap%d", i);
		tap = Ema_Object_Create (M, OBJ_NT_TAP);
		Ema_Object_Attr_Set (M, tap,
			"name",			COMP_CONTENTS,				name,
			"model",		COMP_CONTENTS,				"eth_tap",
			EMAC_EOL);
		if (i != 2)
			{
			sprintf (hier, "s%d.bus_tx0", i);
			Ema_Object_Attr_Set (M, tap, "transmitter", COMP_CONTENTS, hier, EMAC_EOL);
			}
		sprintf (hier, "s%d.bus_rx0", i);
		Ema_Object_Attr_Set (M, tap,
			"receiver",		COMP_CONTENTS,				hier,
			"site",			COMP_CONTENTS,				node [i],
			"bus",			COMP_CONTENTS,				bus,
			"subnet",		COMP_CONTENTS,				seg,
			"path",			COMP_ARRAY_CONTENTS (0),	nt_position ((double) (10 * i), 0.0),
			"path",			COMP_ARRAY_CONTENTS (1),	nt_position ((double) (10 * i), 0.0),
			EMAC_EOL);
		if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
			printf ("nlbu: tap %s failed: %s\n", name, EmaS_Error_Condition);
		}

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
		printf ("nlbu: network attrs failed: %s\n", EmaS_Error_Condition);
	if (Ema_Model_Write (M, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlbu: network write failed: %s\n", EmaS_Error_Condition);
		return 1;
		}
	printf ("nlbu: wrote network '%s'\n", base);
	return 0;
	}
