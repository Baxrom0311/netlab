/* NLFDmk.em.c - builds the field-width probe for NetLab.
 *
 * PROVENANCE: ours.  Derived from ~/netlab-oracles/opnet/ema/src/NLENCmk.em.c (same node and
 * network; the process is new).
 *
 * Question (netlab finding K81): what does the kernel do when an integer wider
 * than a field's declared size is set into it -- refuse it (a failure code, an
 * error), truncate it to the size, or store it whole?  fddi_mac_v4.pr.c:1449-1456
 * sets a bridge's identifier (priority << 48 | address, bridge_dispatch_v2.pr.c:1610,
 * bridge_protocol_entity.pr.c:1169) into fddi_mac_fr's 16-bit int64 field src_addr
 * with the variadic op_pk_nfd_set, and ends the run if the set fails.
 *
 * Every question is asked once, in this order, by processor `pa' at begsim:
 *   A  the FDDI case exactly: op_pk_nfd_set (variadic) of an OpT_Int64 bridge id
 *   B  op_pk_nfd_set_int64 of values just past, and far past, 16 bits signed/unsigned
 *   C  op_pk_nfd_set_int32 into fc, an `integer' field of 8 bits
 *   D  numbered fields of an unformatted packet given an explicit size
 *   E  op_pk_nfd_get_int32 of the int64 field holding the wide value
 * Each set is followed by its read-back and the packet's total size.
 *
 * usage: NLFDmk.dev32.i0.em.x <base>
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
		printf ("nlfd: cannot create a process model: %s\n", EmaS_Error_Condition);
		return 0;
		}

	sv = (Prg_List *) prg_list_create ();
	tv = (Prg_List *) prg_list_create ();
	prg_list_strings_append (tv,
		"int\t\t\tme_a;",
		"char\t\t\tmyname [128];",
		"Packet*\t\t\tfr; Packet* un;",
		"OpT_Int64\t\tbid;",
		"OpT_Int64\t\tv64;",
		"int\t\t\tv32;",
		"Compcode\t\trc;",
		PRGC_NIL);

	hb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (hb,
		"#include <stdio.h>",
		"#include <string.h>",
		"static void nlfd_hex (const char* tag, OpT_Int64 v);",
		"static void nlfd_nfd64 (const char* tag, Packet* p, const char* fd, OpT_Int64 v);",
		"static void nlfd_nfd32 (const char* tag, Packet* p, const char* fd, int v);",
		PRGC_NIL);

	fb  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (fb,
		"static void",
		"nlfd_hex (const char* tag, OpT_Int64 v)",
		"\t{",
		"\tOpT_uInt64\tu = (OpT_uInt64) v;",
		"\tFIN (nlfd_hex (tag, v));",
		"\tprintf (\"%s=0x%08x%08x\", tag, (unsigned int) (u >> 32), (unsigned int) (u & 0xffffffffU));",
		"\tFOUT;",
		"\t}",
		"",
		"static void",
		"nlfd_nfd64 (const char* tag, Packet* p, const char* fd, OpT_Int64 v)",
		"\t{",
		"\tCompcode\trc1, rc2;",
		"\tOpT_Int64\tback = 0x5a5a;",
		"\tFIN (nlfd_nfd64 (tag, p, fd, v));",
		"\trc1 = op_pk_nfd_set_int64 (p, fd, v);",
		"\trc2 = op_pk_nfd_get_int64 (p, fd, &back);",
		"\tprintf (\"NLFD %s: set_int64 %s rc=%d \", tag, fd, (int) rc1); nlfd_hex (\"put\", v);",
		"\tprintf (\" get rc=%d \", (int) rc2); nlfd_hex (\"got\", back);",
		"\tprintf (\" same=%d total_size=%d\\n\", (int) (back == v), (int) op_pk_total_size_get (p));",
		"\tfflush (stdout);",
		"\tFOUT;",
		"\t}",
		"",
		"static void",
		"nlfd_nfd32 (const char* tag, Packet* p, const char* fd, int v)",
		"\t{",
		"\tCompcode\trc1, rc2;",
		"\tint\t\t\tback = 0x5a5a;",
		"\tFIN (nlfd_nfd32 (tag, p, fd, v));",
		"\trc1 = op_pk_nfd_set_int32 (p, fd, v);",
		"\trc2 = op_pk_nfd_get_int32 (p, fd, &back);",
		"\tprintf (\"NLFD %s: set_int32 %s rc=%d put=%d get rc=%d got=%d same=%d total_size=%d\\n\", tag, fd,",
		"\t\t(int) rc1, v, (int) rc2, back, (int) (back == v), (int) op_pk_total_size_get (p));",
		"\tfflush (stdout);",
		"\tFOUT;",
		"\t}",
		PRGC_NIL);
	db  = (Prg_List *) prg_list_create ();
	tb  = (Prg_List *) prg_list_create ();
	cp  = (Prg_List *) prg_list_create ();
	mc  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (mc,
		"netlab field-width probe.  Not a model: a measurement harness.",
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
		"\tprintf (\"NLFD START success=%d failure=%d\\n\", (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);",
		"\t/* priority 32768 over address 0x0000ffff00000003, as bridge_dispatch_v2.pr.c:1610 composes it */",
		"\tbid = (OpT_Int64) (((OpT_uInt64) 0x8000ffffU << 32) | (OpT_uInt64) 3);",
		"\tfr = op_pk_create_fmt (\"fddi_mac_fr\");",
		"\tprintf (\"NLFD made fr=%d fresh total_size=%d\\n\", (int) (fr != OPC_NIL), (int) op_pk_total_size_get (fr));",
		"\tfflush (stdout);",
		"\t/* A: exactly what fddi_mac_v4.pr.c:1451 does */",
		"\trc = op_pk_nfd_set (fr, \"src_addr\", bid);",
		"\tv64 = 0x5a5a;",
		"\top_pk_nfd_get_int64 (fr, \"src_addr\", &v64);",
		"\tprintf (\"NLFD A: variadic set src_addr rc=%d \", (int) rc); nlfd_hex (\"put\", bid); printf (\" \"); nlfd_hex (\"got\", v64);",
		"\tprintf (\" same=%d is_set=%d total_size=%d\\n\", (int) (v64 == bid), (int) op_pk_nfd_is_set (fr, \"src_addr\"), (int) op_pk_total_size_get (fr));",
		"\tfflush (stdout);",
		"\t/* B: the typed form, at and past the 16-bit edges */",
		"\tnlfd_nfd64 (\"B1\", fr, \"src_addr\", (OpT_Int64) 32767);",
		"\tnlfd_nfd64 (\"B2\", fr, \"src_addr\", (OpT_Int64) 32768);",
		"\tnlfd_nfd64 (\"B3\", fr, \"src_addr\", (OpT_Int64) 65535);",
		"\tnlfd_nfd64 (\"B4\", fr, \"src_addr\", (OpT_Int64) 65536);",
		"\tnlfd_nfd64 (\"B5\", fr, \"src_addr\", (OpT_Int64) -40000);",
		"\tnlfd_nfd64 (\"B6\", fr, \"src_addr\", bid);",
		"\tnlfd_nfd64 (\"B7\", fr, \"dest_addr\", (OpT_Int64) -2);",
		"\t/* C: an `integer' field of 8 bits */",
		"\tnlfd_nfd32 (\"C1\", fr, \"fc\", 255);",
		"\tnlfd_nfd32 (\"C2\", fr, \"fc\", 256);",
		"\tnlfd_nfd32 (\"C3\", fr, \"fc\", 70000);",
		"\tnlfd_nfd32 (\"C4\", fr, \"fc\", -200);",
		"\t/* D: numbered fields of an unformatted packet, with an explicit size */",
		"\tun = op_pk_create (0);",
		"\trc = op_pk_fd_set_int32 (un, 0, 300, 8);",
		"\tv32 = 0x5a5a; op_pk_fd_get_int32 (un, 0, &v32);",
		"\tprintf (\"NLFD D1: fd_set_int32 size 8 rc=%d put=300 got=%d total_size=%d\\n\", (int) rc, v32, (int) op_pk_total_size_get (un));",
		"\trc = op_pk_fd_set_int64 (un, 1, bid, 16);",
		"\tv64 = 0x5a5a; op_pk_fd_get_int64 (un, 1, &v64);",
		"\tprintf (\"NLFD D2: fd_set_int64 size 16 rc=%d \", (int) rc); nlfd_hex (\"put\", bid); printf (\" \"); nlfd_hex (\"got\", v64);",
		"\tprintf (\" same=%d total_size=%d\\n\", (int) (v64 == bid), (int) op_pk_total_size_get (un));",
		"\tfflush (stdout);",
		"\t/* E: the 32-bit read of the int64 field that holds the wide value */",
		"\top_pk_nfd_set_int64 (fr, \"src_addr\", bid);",
		"\tv32 = 0x5a5a;",
		"\trc = op_pk_nfd_get_int32 (fr, \"src_addr\", &v32);",
		"\tprintf (\"NLFD E: get_int32 of src_addr rc=%d got=%d (0x%08x)\\n\", (int) rc, v32, (unsigned int) v32);",
		"\tprintf (\"NLFD DONE\\n\");",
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
		printf ("nlfd: INIT state failed: %s\n", EmaS_Error_Condition);

	idle = Ema_Object_Create (M, OBJ_PR_STATE);
	Ema_Object_Attr_Set (M, idle,
		"name",			COMP_CONTENTS,	"IDLE",
		"Exit Execs",	COMP_CONTENTS,	xcode,
		"status",		COMP_TOGGLE,	EMAC_DISABLED,	/* unforced */
		"position",		COMP_CONTENTS,	pr_position (300.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_DISABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlfd: IDLE state failed: %s\n", EmaS_Error_Condition);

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
		printf ("nlfd: transition failed: %s\n", EmaS_Error_Condition);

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
		printf ("nlfd: self transition failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"state vars",			COMP_CONTENTS,	sv,
		"temp vars",			COMP_CONTENTS,	tv,
		"header block",			COMP_CONTENTS,	hb,
		"function block",		COMP_CONTENTS,	fb,
		"diag block",			COMP_CONTENTS,	db,
		"termination block",	COMP_CONTENTS,	tb,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlfd: code blocks failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"child processes",		COMP_CONTENTS,	cp,
		"model comments",		COMP_CONTENTS,	mc,
		"ext fileset",			COMP_CONTENTS,	ef,
		"packet formats",		COMP_CONTENTS,	pf,
		"simulation attributes",COMP_INTENDED,	EMAC_DISABLED,
		"ODB labels",			COMP_CONTENTS,	od,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlfd: model attrs failed: %s\n", EmaS_Error_Condition);

	Ema_Model_Attr_Set (M,
		"ODB labels descriptions",			COMP_CONTENTS,	odd,
		"code language",					COMP_CONTENTS,	"C",
		"temp vars in diagnostic block",	COMP_TOGGLE,	EMAC_ENABLED,
		"temp vars in termination block",	COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlfd: model attrs 2 failed: %s\n", EmaS_Error_Condition);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlfd: process write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlfd: wrote %s.pr.m\n", out_base);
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
		printf ("nlfd: pa failed: %s\n", EmaS_Error_Condition);

	pb = Ema_Object_Create (M, OBJ_ND_PROCESSOR);
	Ema_Object_Attr_Set (M, pb,
		"name",				COMP_CONTENTS,	"pb",
		"process model",	COMP_CONTENTS,	(char *) proc,
		"begsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"endsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"position",			COMP_CONTENTS,	nd_position (160.0, 60.0),
		EMAC_EOL);
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlfd: pb failed: %s\n", EmaS_Error_Condition);

	comments = (Prg_List *) prg_list_create ();
	prg_list_strings_append (comments, "netlab field-width probe node: two identical probe processors.", PRGC_NIL);
	keywords = (Prg_List *) prg_list_create ();
	prg_list_strings_append (keywords, "node", "netlab", PRGC_NIL);

	Ema_Model_Attr_Set (M,
		"model comments",	COMP_CONTENTS,	comments,
		"keywords",			COMP_CONTENTS,	keywords,
		"fixed icon",		COMP_CONTENTS,	"node",
		"tooltip",			COMP_CONTENTS,	"netlab field-width probe",
		"doc file",			COMP_CONTENTS,	"nt_node",
		EMAC_EOL);

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlfd: node write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlfd: wrote %s.nd.m\n", out_base);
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
		printf ("nlfd: network write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlfd: wrote network '%s'\n", base);
	return 1;
	}

int
main (int argc, char* argv [])
	{
	char	base [64], proc [80], node [80];

	if (argc < 2)
		{
		printf ("usage: NLFDmk.em.x <base>\n");
		return 1;
		}
	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);

	strcpy (base, argv [1]);
	sprintf (proc, "%sP", base);
	sprintf (node, "%sN", base);

	if (!write_probe_process (proc))		return 1;
	if (!write_node_model (node, proc))		return 1;
	if (!write_network (base, node))		return 1;
	printf ("nlfd: ALL WRITTEN\n");
	return 0;
	}
