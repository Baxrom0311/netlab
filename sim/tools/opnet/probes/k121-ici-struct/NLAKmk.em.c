/* NLAKmk.em.c - builds the ICI attribute probe for NetLab (findings K121 and K2).
 *
 * PROVENANCE: ours (2026-12-24).  Derived from sim/tools/opnet/probes/k6-struct-fields/NLSXmk.em.c
 * (same node, network and state machine, run and measured in the VM on 2026-12-23); the process
 * code is new.
 *
 * Questions.  K121: what op_ici_attr_get answers for a STRUCTURE attribute that nothing set and
 * whose format declares an empty default -- ams_aal_handle's `sscop prohandle`
 * (atm/ams_aal_handle.ic.m), the very read ams_aal_disp_v3 makes at every connection interrupt of
 * a data VC (ams_aal_disp_v3.pr.c:915-920 of the shipped file) and ends the run on if it fails.
 * K2: what it answers for an INTEGER attribute with an empty default -- atm_conn_ici's
 * `payload type` (atm/atm_conn_ici.ic.m).  Controls beside each: a structure attribute set and
 * read back, and an integer attribute whose default is 0 (or -1).
 *
 * Each question is its own network, because a get that the kernel treats as fatal ends the run
 * and would hide whatever came after it:
 *     NLAKmk.dev32.i0.em.x <base> s      the structure questions (S lines)
 *     NLAKmk.dev32.i0.em.x <base> i      the integer questions   (I lines)
 *     NLAKmk.dev32.i0.em.x <base> k      K2's other kinds        (K lines, added 2026-12-24 after
 *                                         I2 read SUCCESS and 0): a second and third integer from
 *                                         ip_encap_req_v4, a double of ip_encap_ind_v4 with a set-
 *                                         and-got control, and udp_command_inet's empty structure
 *                                         beside its OPC_NIL one. The installation's 138 .ic.m
 *                                         declare only integer, double and structure attributes, so
 *                                         no string, toggle or objid kind exists to probe.
 *     NLAKmk.dev32.i0.em.x <base> d      the routing-protocol question, for a probe NODE inside
 *                                         the ATM capture's network (D lines): does the simulation
 *                                         attribute exist, and what does the ATM models' own
 *                                         ams_atm_DRP_sim_attr_get answer. Its own network is not
 *                                         run: nothing in it links the ATM support files.
 *     op_runsim -net_name <base> -duration 1 -seed 11 -noprompt
 *
 * The process code is nlak_code.c beside this file (the WHICH constant aside); the function block
 * is the two lines of nlak_fb.c.  sim/modules/refport/tests/k121_ici_probe.c is the same text
 * compiled against our kernel (rule 10 of ~/netlab-oracles/opnet/ema/README.md).  Like NLSX, the process
 * schedules nothing, so there is nothing for a stop counter to bound (rule 11): INIT runs once at
 * begsim, IDLE takes the endsim interrupt.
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
static char				nlak_which = 's';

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
write_probe_process (const char* out_base, const char* which_line)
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
		printf ("nlak: cannot create a process model: %s\n", EmaS_Error_Condition);
		return 0;
		}

	sv = (Prg_List *) prg_list_create ();
	tv = (Prg_List *) prg_list_create ();
	prg_list_strings_append (tv,
		"char\t\t\tmyname [128];",
		"Ici*\t\t\tici;",
		"void*\t\t\tp;",
		"int\t\t\tiv;",
		"double\t\t\tdv;",
		"Compcode\t\trc; Compcode rc2;",
		PRGC_NIL);

	hb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (hb,
		"#include <stdio.h>",
		"#include <string.h>",
		which_line,
		/* Only the `d` process links ams_atm_sim_attr_cache: in any other the call must not
		   exist, or the binder fails on the unresolved symbol (measured 2026-12-24, all three
		   ICI networks). */
		nlak_which == 'd' ? "#define NLAK_DRP() ((int) ams_atm_DRP_sim_attr_get (OPC_FALSE))"
		                  : "#define NLAK_DRP() (-99)",
		PRGC_NIL);

	fb  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (fb,
		"/* The sentinel's address must differ from anything a get can leave in p. A string-kind get",
		" * through the untyped op_ici_attr_get copies its bytes over p, and an empty string clears p's",
		" * low byte only (a defect of ours, finding K144); a sentinel whose address ends in 0x00 then",
		" * reads as untouched (our K10, seen 2026-12-25 after a relink moved it). Of two adjacent",
		" * bytes, at most one has an address ending in 0x00, so nlak_sentinel names the other. */",
		"static char nlak_sentinel_area[2];",
		"#define nlak_sentinel (nlak_sentinel_area[(((size_t) nlak_sentinel_area) & 0xff) == 0])",
		"static int nlak_target = 0;",
		"int ams_atm_DRP_sim_attr_get (int trace_active);",
		PRGC_NIL);
	db  = (Prg_List *) prg_list_create ();
	tb  = (Prg_List *) prg_list_create ();
	cp  = (Prg_List *) prg_list_create ();
	mc  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (mc,
		"netlab ICI attribute probe (K121, K2).  Not a model: a measurement harness.",
		PRGC_NIL);
	ef  = (Prg_List *) prg_list_create ();
	/* 'd': the ATM models' own cache of the routing-protocol attribute, installed and compiled
	   (ams_atm_sim_attr_cache has a dev32 object); only in a network that carries the ATM models. */
	if (nlak_which == 'd')
		prg_list_strings_append (ef, "ams_atm_sim_attr_cache", PRGC_NIL);
	pf  = (Prg_List *) prg_list_create ();
	od  = (Prg_List *) prg_list_create ();
	odd = (Prg_List *) prg_list_create ();

	code = (Prg_List *) prg_list_create ();
	prg_list_strings_append (code,
		"myname[0] = '\\0';",
		"op_ima_obj_attr_get (op_id_self (), \"name\", myname);",
		"if (strcmp (myname, \"pa\") == 0)",
		"\t{",
		"\tprintf (\"NLAK START which=%c success=%d failure=%d\\n\", NLAK_WHICH, (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);",
		"\tfflush (stdout);",
		"\tif (NLAK_WHICH == 's')",
		"\t\t{",
		"\t\tici = op_ici_create (\"ams_aal_handle\");",
		"\t\tprintf (\"NLAK S0: ici_create ams_aal_handle nil=%d\\n\", (int) (ici == OPC_NIL));",
		"\t\tfflush (stdout);",
		"\t\tp = (void *) &nlak_sentinel;",
		"\t\trc = op_ici_attr_get (ici, \"sscop prohandle\", &p);",
		"\t\tprintf (\"NLAK S1: unset structure, empty default: rc=%d untouched=%d nil=%d\\n\", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));",
		"\t\tfflush (stdout);",
		"\t\trc = op_ici_attr_set (ici, \"aal prohandle\", (void *) &nlak_target);",
		"\t\tp = (void *) &nlak_sentinel;",
		"\t\trc2 = op_ici_attr_get (ici, \"aal prohandle\", &p);",
		"\t\tprintf (\"NLAK S2: structure set then got: rc_set=%d rc_get=%d same=%d\\n\", (int) rc, (int) rc2, (int) (p == (void *) &nlak_target));",
		"\t\tfflush (stdout);",
		"\t\tiv = -7;",
		"\t\trc = op_ici_attr_get (ici, \"sscop connection exists\", &iv);",
		"\t\tprintf (\"NLAK S3: unset integer, default 0: rc=%d value=%d\\n\", (int) rc, iv);",
		"\t\tfflush (stdout);",
		"\t\top_ici_destroy (ici);",
		"\t\t}",
		"\telse if (NLAK_WHICH == 'i')",
		"\t\t{",
		"\t\tici = op_ici_create (\"atm_conn_ici\");",
		"\t\tprintf (\"NLAK I0: ici_create atm_conn_ici nil=%d\\n\", (int) (ici == OPC_NIL));",
		"\t\tfflush (stdout);",
		"\t\tiv = -7;",
		"\t\trc = op_ici_attr_get (ici, \"primitive\", &iv);",
		"\t\tprintf (\"NLAK I1: unset integer, default -1: rc=%d value=%d\\n\", (int) rc, iv);",
		"\t\tfflush (stdout);",
		"\t\tiv = -7;",
		"\t\trc = op_ici_attr_get (ici, \"payload type\", &iv);",
		"\t\tprintf (\"NLAK I2: unset integer, empty default: rc=%d untouched=%d value=%d\\n\", (int) rc, (int) (iv == -7), iv);",
		"\t\tfflush (stdout);",
		"\t\top_ici_destroy (ici);",
		"\t\t}",
		"\telse if (NLAK_WHICH == 'd')",
		"\t\t{",
		"\t\tiv = (int) op_ima_sim_attr_exists (\"ATM Dynamic Routing Protocol\");",
		"\t\tprintf (\"NLAK D1: simulation attribute ATM Dynamic Routing Protocol exists=%d\\n\", iv);",
		"\t\tfflush (stdout);",
		"\t\tiv = NLAK_DRP ();",
		"\t\tprintf (\"NLAK D2: ams_atm_DRP_sim_attr_get=%d (0 distance vector, 1 explicit PNNI, 2 fast-mode PNNI)\\n\", iv);",
		"\t\tfflush (stdout);",
		"\t\t}",
		"\telse",
		"\t\t{",
		"\t\tici = op_ici_create (\"ip_encap_req_v4\");",
		"\t\tprintf (\"NLAK K0: ici_create ip_encap_req_v4 nil=%d\\n\", (int) (ici == OPC_NIL));",
		"\t\tfflush (stdout);",
		"\t\tiv = -7;",
		"\t\trc = op_ici_attr_get (ici, \"dest_addr\", &iv);",
		"\t\tprintf (\"NLAK K1: unset integer, empty default, ip_encap_req_v4 dest_addr: rc=%d untouched=%d value=%d\\n\", (int) rc, (int) (iv == -7), iv);",
		"\t\tfflush (stdout);",
		"\t\tiv = -7;",
		"\t\trc = op_ici_attr_get (ici, \"multicast_major_port\", &iv);",
		"\t\tprintf (\"NLAK K2: unset integer, empty default, ip_encap_req_v4 multicast_major_port: rc=%d untouched=%d value=%d\\n\", (int) rc, (int) (iv == -7), iv);",
		"\t\tfflush (stdout);",
		"\t\tiv = -7;",
		"\t\trc = op_ici_attr_get (ici, \"TTL\", &iv);",
		"\t\tprintf (\"NLAK K3: unset integer, default 32: rc=%d value=%d\\n\", (int) rc, iv);",
		"\t\tfflush (stdout);",
		"\t\top_ici_destroy (ici);",
		"\t\tici = op_ici_create (\"ip_encap_ind_v4\");",
		"\t\tprintf (\"NLAK K4: ici_create ip_encap_ind_v4 nil=%d\\n\", (int) (ici == OPC_NIL));",
		"\t\tfflush (stdout);",
		"\t\tdv = -7.5;",
		"\t\trc = op_ici_attr_get (ici, \"iface_load\", &dv);",
		"\t\tprintf (\"NLAK K5: unset double, empty default, ip_encap_ind_v4 iface_load: rc=%d untouched=%d value=%.17g\\n\", (int) rc, (int) (dv == -7.5), dv);",
		"\t\tfflush (stdout);",
		"\t\trc = op_ici_attr_set (ici, \"iface_speed\", 1.5e6);",
		"\t\tdv = -7.5;",
		"\t\trc2 = op_ici_attr_get (ici, \"iface_speed\", &dv);",
		"\t\tprintf (\"NLAK K6: double set then got: rc_set=%d rc_get=%d value=%.17g\\n\", (int) rc, (int) rc2, dv);",
		"\t\tfflush (stdout);",
		"\t\tiv = -7;",
		"\t\trc = op_ici_attr_get (ici, \"Type of Service\", &iv);",
		"\t\tprintf (\"NLAK K7: unset integer, default 0: rc=%d value=%d\\n\", (int) rc, iv);",
		"\t\tfflush (stdout);",
		"\t\top_ici_destroy (ici);",
		"\t\tici = op_ici_create (\"udp_command_inet\");",
		"\t\tprintf (\"NLAK K8: ici_create udp_command_inet nil=%d\\n\", (int) (ici == OPC_NIL));",
		"\t\tfflush (stdout);",
		"\t\tp = (void *) &nlak_sentinel;",
		"\t\trc = op_ici_attr_get (ici, \"rem_addr\", &p);",
		"\t\tprintf (\"NLAK K9: unset structure, empty default, udp_command_inet rem_addr: rc=%d untouched=%d nil=%d\\n\", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));",
		"\t\tfflush (stdout);",
		"\t\tp = (void *) &nlak_sentinel;",
		"\t\trc = op_ici_attr_get (ici, \"src_addr\", &p);",
		"\t\tprintf (\"NLAK K10: unset structure, default OPC_NIL: rc=%d untouched=%d nil=%d\\n\", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));",
		"\t\tfflush (stdout);",
		"\t\top_ici_destroy (ici);",
		"\t\t}",
		"\tprintf (\"NLAK DONE\\n\");",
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
		printf ("nlak: INIT state failed: %s\n", EmaS_Error_Condition);

	idle = Ema_Object_Create (M, OBJ_PR_STATE);
	Ema_Object_Attr_Set (M, idle,
		"name",			COMP_CONTENTS,	"IDLE",
		"Exit Execs",	COMP_CONTENTS,	xcode,
		"status",		COMP_TOGGLE,	EMAC_DISABLED,	/* unforced */
		"position",		COMP_CONTENTS,	pr_position (300.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_DISABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlak: IDLE state failed: %s\n", EmaS_Error_Condition);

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
		printf ("nlak: transition failed: %s\n", EmaS_Error_Condition);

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
		printf ("nlak: self transition failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"state vars",			COMP_CONTENTS,	sv,
		"temp vars",			COMP_CONTENTS,	tv,
		"header block",			COMP_CONTENTS,	hb,
		"function block",		COMP_CONTENTS,	fb,
		"diag block",			COMP_CONTENTS,	db,
		"termination block",	COMP_CONTENTS,	tb,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlak: code blocks failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"child processes",		COMP_CONTENTS,	cp,
		"model comments",		COMP_CONTENTS,	mc,
		"ext fileset",			COMP_CONTENTS,	ef,
		"packet formats",		COMP_CONTENTS,	pf,
		"simulation attributes",COMP_INTENDED,	EMAC_DISABLED,
		"ODB labels",			COMP_CONTENTS,	od,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlak: model attrs failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"ODB labels descriptions",			COMP_CONTENTS,	odd,
		"code language",					COMP_CONTENTS,	"C",
		"temp vars in diagnostic block",	COMP_TOGGLE,	EMAC_ENABLED,
		"temp vars in termination block",	COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlak: model attrs 2 failed: %s\n", EmaS_Error_Condition);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlak: process write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlak: wrote %s.pr.m\n", out_base);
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
		printf ("nlak: pa failed: %s\n", EmaS_Error_Condition);

	pb = Ema_Object_Create (M, OBJ_ND_PROCESSOR);
	Ema_Object_Attr_Set (M, pb,
		"name",				COMP_CONTENTS,	"pb",
		"process model",	COMP_CONTENTS,	(char *) proc,
		"begsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"endsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"position",			COMP_CONTENTS,	nd_position (160.0, 60.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlak: pb failed: %s\n", EmaS_Error_Condition);

	comments = (Prg_List *) prg_list_create ();
	prg_list_strings_append (comments, "netlab ICI attribute probe node: two identical probe processors.", PRGC_NIL);
	keywords = (Prg_List *) prg_list_create ();
	prg_list_strings_append (keywords, "node", "netlab", PRGC_NIL);

	Ema_Model_Attr_Set (M,
		"model comments",	COMP_CONTENTS,	comments,
		"keywords",			COMP_CONTENTS,	keywords,
		"fixed icon",		COMP_CONTENTS,	"node",
		"tooltip",			COMP_CONTENTS,	"netlab ICI attribute probe",
		"doc file",			COMP_CONTENTS,	"nt_node",
		EMAC_EOL);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlak: node write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlak: wrote %s.nd.m\n", out_base);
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
		printf ("nlak: network write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlak: wrote network '%s'\n", base);
	return 1;
	}

int
main (int argc, char* argv [])
	{
	char	base [64], proc [80], node [80], which_line [64];

	if (argc < 3 || (strcmp (argv [2], "s") != 0 && strcmp (argv [2], "i") != 0 && strcmp (argv [2], "k") != 0 && strcmp (argv [2], "d") != 0))
		{
		printf ("usage: NLAKmk.em.x <base> s|i|k|d\n");
		return 1;
		}
	if (strncmp (argv [1], "NLAK", 4) != 0)
		{
		printf ("nlak: base '%s' does not start NLAK - refused\n", argv [1]);
		return 1;
		}
	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);

	strcpy (base, argv [1]);
	sprintf (proc, "%sP", base);
	sprintf (node, "%sN", base);
	sprintf (which_line, "#define NLAK_WHICH '%c'", argv [2][0]);
	nlak_which = argv [2][0];

	if (!write_probe_process (proc, which_line))	return 1;
	if (!write_node_model (node, proc))				return 1;
	if (!write_network (base, node))				return 1;
	printf ("nlak: ALL WRITTEN (%s)\n", which_line);
	return 0;
	}
