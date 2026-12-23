/* NLPGmk.em.c - builds the processing-gain probe for NetLab (finding W29).
 *
 * PROVENANCE: ours.  The process, node and network writers follow
 * ~/netlab-oracles/opnet/ema/src/NLFDmk.em.c (K81), which ran; the radio
 * objects' EMA names are the ones Wireless-07-07 (Tables 6-9 to 6-12) lists and
 * the ones Ema_Model_Code_Gen wrote for the shipped comm_station_adv node model
 * (~/netlab-oracles/opnet/ema/nodes/comm_station_adv.em.c).
 *
 * Question: a radio receiver channel's "processing gain" is a toggle-double,
 * disabled by default, and Wireless-06-11 says that when it is disabled "the
 * value of this attribute is assigned the channel's bandwidth divided by the
 * channel's data rate (bandwidth / data rate)", in dB.  dra_ber.ps.c:35-38 reads
 * OPC_TDA_RA_PROC_GAIN and adds it to the SNR.  Is that value the ratio, or its
 * decibel value, and over which units (bandwidth is entered in kHz)?
 *
 * Six configurations, each a node pair `pgN' (sends) and `pgNr' (receives
 * only), both at the same point, so every reception is at distance 0 (no
 * closure question, path loss 1).  Each configuration has its own band, so no
 * configuration hears another (dra_chanmatch: non-overlapping bands are ignored).
 *
 *   N  bandwidth  data rate  processing gain
 *   1  1000 kHz   10 kbit/s  disabled, set so explicitly
 *   2  22000 kHz  1 Mbit/s   disabled, set so explicitly
 *   3  1000 kHz   10 kbit/s  not set at all: the model's default
 *   4  1000 kHz   10 kbit/s  enabled, 3.0      (the control)
 *   5  10 kHz     1 Mbit/s   disabled, set so explicitly (bandwidth below the rate)
 *   6  1000 kHz   10 kbit/s  disabled; at begsim the process sets both channels'
 *                            bandwidth to 22000 kHz (as wlan_mac does), so this
 *                            asks whether the value follows a run-time change
 *
 * pgN sends 101 packets of 1000 bits, 0.15 s apart from t = 1 s, setting its own
 * transmitter channel's power before each so that the SNR steps by 1 dB from
 * -50 dB (computed from dra_bkgnoise's noise for the channel's bandwidth in Hz).
 * Every receiver in the pair prints, per packet, the TDAs the ber stage reads and
 * writes, and op_tbl_mod_ber of the receiver's own table at the SNR plus each
 * candidate gain, so the BER the pipeline wrote can be matched to a candidate.
 * The ecc threshold is 1.0 so that no packet is dropped before the process sees it.
 *
 * usage: NLPGmk.dev32.i0.em.x NLPG0
 *        op_runsim -net_name NLPG0 -duration 20 -seed 11 -noprompt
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

#define NLPG_NCFG	6
static const double	cfg_bw_khz [NLPG_NCFG + 1]	= { 0.0, 1000.0, 22000.0, 1000.0, 1000.0, 10.0, 1000.0 };
static const double	cfg_rate [NLPG_NCFG + 1]	= { 0.0, 1.0e4, 1.0e6, 1.0e4, 1.0e4, 1.0e6, 1.0e4 };
static const double	cfg_fmhz [NLPG_NCFG + 1]	= { 0.0, 100.0, 200.0, 300.0, 400.0, 500.0, 600.0 };
/* 0: disabled, set explicitly; 1: not set; 2: enabled 3.0 */
static const int	cfg_pg [NLPG_NCFG + 1]		= { 0, 0, 0, 1, 2, 0, 0 };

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

static void
check (const char* what)
	{
	if (EmaS_Oper_Status == EMAC_COMPCODE_FAILURE)
		printf ("nlpg: %s failed: %s\n", what, EmaS_Error_Condition);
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
		printf ("nlpg: cannot create a process model: %s\n", EmaS_Error_Condition);
		return 0;
		}

	/* no state variables: every interrupt finds what it needs again */
	sv = (Prg_List *) prg_list_create ();
	tv = (Prg_List *) prg_list_create ();
	prg_list_strings_append (tv,
		"int\t\t\tnlpg_type;",
		PRGC_NIL);

	hb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (hb,
		"#include <stdio.h>",
		"#include <string.h>",
		"#include <math.h>",
		"#define NLPG_T0\t\t1.0",
		"#define NLPG_DT\t\t0.15",
		"#define NLPG_NPK\t101",
		"#define NLPG_SMIN\t(-50.0)",
		"static int  nlpg_who (char* name, int* rx_only);",
		"static void nlpg_chans (Objid* rxch, Objid* txch);",
		"static void nlpg_attrs (const char* tag, const char* name, Objid rxch, Objid txch);",
		"static void nlpg_begsim (void);",
		"static void nlpg_send (void);",
		"static void nlpg_recv (void);",
		"static double nlpg_tdd (Packet* p, int idx, int* set);",
		PRGC_NIL);

	fb = (Prg_List *) prg_list_create ();
	prg_list_strings_append (fb,
		"static int",
		"nlpg_who (char* name, int* rx_only)",
		"\t{",
		"\tint\t\tcfg;",
		"\tFIN (nlpg_who (name, rx_only));",
		"\tname [0] = '\\0';",
		"\top_ima_obj_attr_get (op_topo_parent (op_id_self ()), \"name\", name);",
		"\tcfg = 0;",
		"\t*rx_only = 0;",
		"\tif (strncmp (name, \"pg\", 2) == 0 && name [2] >= '1' && name [2] <= '6')",
		"\t\t{",
		"\t\tcfg = name [2] - '0';",
		"\t\t*rx_only = (name [3] == 'r');",
		"\t\t}",
		"\tFRET (cfg);",
		"\t}",
		"",
		"static void",
		"nlpg_chans (Objid* rxch, Objid* txch)",
		"\t{",
		"\tObjid\tmy, tx, rx, c;",
		"\tFIN (nlpg_chans (rxch, txch));",
		"\tmy = op_id_self ();",
		"\ttx = op_topo_assoc (my, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_RATX, 0);",
		"\trx = op_topo_assoc (my, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_RARX, 0);",
		"\tc = OPC_OBJID_INVALID;",
		"\top_ima_obj_attr_get (tx, \"channel\", &c);",
		"\t*txch = op_topo_child (c, OPC_OBJTYPE_RATXCH, 0);",
		"\tc = OPC_OBJID_INVALID;",
		"\top_ima_obj_attr_get (rx, \"channel\", &c);",
		"\t*rxch = op_topo_child (c, OPC_OBJTYPE_RARXCH, 0);",
		"\tFOUT;",
		"\t}",
		"",
		"static void",
		"nlpg_attrs (const char* tag, const char* name, Objid rxch, Objid txch)",
		"\t{",
		"\tdouble\t\tv;",
		"\tCompcode\trc;",
		"\tFIN (nlpg_attrs (tag, name, rxch, txch));",
		"\tv = -7.0; rc = op_ima_obj_attr_get (rxch, \"bandwidth\", &v);",
		"\tprintf (\"NLPG ATTR %s %s rx bandwidth rc=%d v=%.17g\\n\", tag, name, (int) rc, v);",
		"\tv = -7.0; rc = op_ima_obj_attr_get (rxch, \"data rate\", &v);",
		"\tprintf (\"NLPG ATTR %s %s rx data_rate rc=%d v=%.17g\\n\", tag, name, (int) rc, v);",
		"\tv = -7.0; rc = op_ima_obj_attr_get (rxch, \"min frequency\", &v);",
		"\tprintf (\"NLPG ATTR %s %s rx min_frequency rc=%d v=%.17g\\n\", tag, name, (int) rc, v);",
		"\tv = -7.0; rc = op_ima_obj_attr_get (rxch, \"processing gain\", &v);",
		"\tprintf (\"NLPG ATTR %s %s rx processing_gain rc=%d v=%.17g\\n\", tag, name, (int) rc, v);",
		"\tv = -7.0; rc = op_ima_obj_attr_get (txch, \"bandwidth\", &v);",
		"\tprintf (\"NLPG ATTR %s %s tx bandwidth rc=%d v=%.17g\\n\", tag, name, (int) rc, v);",
		"\tv = -7.0; rc = op_ima_obj_attr_get (txch, \"data rate\", &v);",
		"\tprintf (\"NLPG ATTR %s %s tx data_rate rc=%d v=%.17g\\n\", tag, name, (int) rc, v);",
		"\tv = -7.0; rc = op_ima_obj_attr_get (txch, \"min frequency\", &v);",
		"\tprintf (\"NLPG ATTR %s %s tx min_frequency rc=%d v=%.17g\\n\", tag, name, (int) rc, v);",
		"\tfflush (stdout);",
		"\tFOUT;",
		"\t}",
		"",
		"static void",
		"nlpg_begsim (void)",
		"\t{",
		"\tchar\t\tname [128];",
		"\tint\t\t\tcfg, rx_only;",
		"\tObjid\t\trxch, txch;",
		"\tCompcode\trc1, rc2, rc3, rc4;",
		"\tFIN (nlpg_begsim ());",
		"\tcfg = nlpg_who (name, &rx_only);",
		"\tif (cfg == 0) FOUT;",
		"\tnlpg_chans (&rxch, &txch);",
		"\tprintf (\"NLPG BEGSIM %s cfg=%d rx_only=%d rxch=%d txch=%d\\n\", name, cfg, rx_only, (int) rxch, (int) txch);",
		"\tnlpg_attrs (\"begsim\", name, rxch, txch);",
		"\tif (cfg == 6)",
		"\t\t{",
		"\t\trc1 = op_ima_obj_attr_set (txch, \"bandwidth\", 22000.0);",
		"\t\trc2 = op_ima_obj_attr_set (txch, \"min frequency\", 700.0);",
		"\t\trc3 = op_ima_obj_attr_set (rxch, \"bandwidth\", 22000.0);",
		"\t\trc4 = op_ima_obj_attr_set (rxch, \"min frequency\", 700.0);",
		"\t\tprintf (\"NLPG SET %s rc=%d %d %d %d\\n\", name, (int) rc1, (int) rc2, (int) rc3, (int) rc4);",
		"\t\tnlpg_attrs (\"after_set\", name, rxch, txch);",
		"\t\t}",
		"\tif (!rx_only)",
		"\t\top_intrpt_schedule_self (NLPG_T0, 0);",
		"\tfflush (stdout);",
		"\tFOUT;",
		"\t}",
		"",
		"static void",
		"nlpg_send (void)",
		"\t{",
		"\tchar\t\tname [128];",
		"\tint\t\t\tcfg, rx_only, k;",
		"\tObjid\t\trxch, txch;",
		"\tdouble\t\tbw, s, noise, p;",
		"\tCompcode\trc;",
		"\tPacket*\t\tpk;",
		"\tFIN (nlpg_send ());",
		"\tcfg = nlpg_who (name, &rx_only);",
		"\tif (cfg == 0 || rx_only) FOUT;",
		"\tnlpg_chans (&rxch, &txch);",
		"\tk = (int) floor ((op_sim_time () - NLPG_T0) / NLPG_DT + 0.5);",
		"\tif (k < 0 || k >= NLPG_NPK) FOUT;",
		"\ts = NLPG_SMIN + (double) k;",
		"\tbw = -7.0;",
		"\top_ima_obj_attr_get (txch, \"bandwidth\", &bw);",
		"\t/* dra_bkgnoise.ps.c, noise figure 1: (0 + 290) * B * 1.379e-23 + B * 1e-26, B in Hz */",
		"\tnoise = (290.0 * 1.379E-23 + 1.0E-26) * bw * 1000.0;",
		"\tp = noise * pow (10.0, s / 10.0);",
		"\trc = op_ima_obj_attr_set (txch, \"power\", p);",
		"\tpk = op_pk_create (1000);",
		"\tprintf (\"NLPG TX %s k=%d t=%.17g target_snr=%.17g power=%.17g set_rc=%d\\n\", name, k, op_sim_time (), s, p, (int) rc);",
		"\tfflush (stdout);",
		"\top_pk_send (pk, 0);",
		"\tif (k + 1 < NLPG_NPK)",
		"\t\top_intrpt_schedule_self (NLPG_T0 + (double) (k + 1) * NLPG_DT, 0);",
		"\tFOUT;",
		"\t}",
		"",
		"static double",
		"nlpg_tdd (Packet* p, int idx, int* set)",
		"\t{",
		"\tdouble\tv;",
		"\tFIN (nlpg_tdd (p, idx, set));",
		"\tv = 0.0;",
		"\t*set = (op_td_is_set (p, idx) ? 1 : 0);",
		"\tif (*set) v = op_td_get_dbl (p, idx);",
		"\tFRET (v);",
		"\t}",
		"",
		"static void",
		"nlpg_recv (void)",
		"\t{",
		"\tchar\t\tname [128];",
		"\tint\t\t\tcfg, rx_only, k, i, s_set [12], nerr, acc;",
		"\tdouble\t\tv [12], cand [7], snr, pg, bw, dr;",
		"\tstatic const int\tidx [12] = { OPC_TDA_RA_SNR, OPC_TDA_RA_PROC_GAIN, OPC_TDA_RA_BER,",
		"\t\tOPC_TDA_RA_RX_BW, OPC_TDA_RA_RX_DRATE, OPC_TDA_RA_RX_FREQ, OPC_TDA_RA_TX_POWER,",
		"\t\tOPC_TDA_RA_RCVD_POWER, OPC_TDA_RA_BKGNOISE, OPC_TDA_RA_NOISE_ACCUM, OPC_TDA_RA_RX_NOISEFIG,",
		"\t\tOPC_TDA_RA_ECC_THRESH };",
		"\tstatic const char*\tlbl [12] = { \"snr\", \"proc_gain\", \"ber\", \"rx_bw\", \"rx_drate\", \"rx_freq\",",
		"\t\t\"tx_power\", \"rcvd_power\", \"bkgnoise\", \"noise_accum\", \"noisefig\", \"ecc_thresh\" };",
		"\tVartype\t\tmod;",
		"\tPacket*\t\tpk;",
		"\tFIN (nlpg_recv ());",
		"\tpk = op_pk_get (op_intrpt_strm ());",
		"\tif (pk == OPC_NIL) FOUT;",
		"\tcfg = nlpg_who (name, &rx_only);",
		"\tk = (int) floor ((op_pk_creation_time_get (pk) - NLPG_T0) / NLPG_DT + 0.5);",
		"\tprintf (\"NLPG RX %s cfg=%d k=%d t=%.17g size=%d\", name, cfg, k, op_sim_time (), (int) op_pk_total_size_get (pk));",
		"\tfor (i = 0; i < 12; i++)",
		"\t\t{",
		"\t\tv [i] = nlpg_tdd (pk, idx [i], &s_set [i]);",
		"\t\tif (s_set [i]) printf (\" %s=%.17g\", lbl [i], v [i]);",
		"\t\telse printf (\" %s=unset\", lbl [i]);",
		"\t\t}",
		"\tnerr = -1; acc = -1;",
		"\tif (op_td_is_set (pk, OPC_TDA_RA_NUM_ERRORS)) nerr = op_td_get_int (pk, OPC_TDA_RA_NUM_ERRORS);",
		"\tif (op_td_is_set (pk, OPC_TDA_RA_PK_ACCEPT)) acc = op_td_get_int (pk, OPC_TDA_RA_PK_ACCEPT);",
		"\tprintf (\" num_errors=%d accept=%d\", nerr, acc);",
		"\tif (s_set [0] && s_set [3] && s_set [4] && op_td_is_set (pk, OPC_TDA_RA_RX_MOD))",
		"\t\t{",
		"\t\tsnr = v [0]; pg = (s_set [1] ? v [1] : 0.0); bw = v [3]; dr = v [4];",
		"\t\tmod = op_td_get_ptr (pk, OPC_TDA_RA_RX_MOD);",
		"\t\tcand [0] = 0.0;",
		"\t\tcand [1] = pg;",
		"\t\tcand [2] = 10.0 * log10 (bw / dr);",
		"\t\tcand [3] = bw / dr;",
		"\t\tcand [4] = 10.0 * log10 (bw / 1000.0 / dr);",
		"\t\tcand [5] = bw / 1000.0 / dr;",
		"\t\tcand [6] = 10.0 * log10 (bw * 1000.0 / dr);",
		"\t\tfor (i = 0; i < 7; i++)",
		"\t\t\tprintf (\" c%d=%.17g:%.17g\", i, cand [i], op_tbl_mod_ber (mod, snr + cand [i]));",
		"\t\t}",
		"\tprintf (\"\\n\");",
		"\tfflush (stdout);",
		"\top_pk_destroy (pk);",
		"\tFOUT;",
		"\t}",
		PRGC_NIL);
	db  = (Prg_List *) prg_list_create ();
	tb  = (Prg_List *) prg_list_create ();
	cp  = (Prg_List *) prg_list_create ();
	mc  = (Prg_List *) prg_list_create ();
	prg_list_strings_append (mc,
		"netlab processing-gain probe (finding W29).  Not a model: a measurement harness.",
		PRGC_NIL);
	ef  = (Prg_List *) prg_list_create ();
	pf  = (Prg_List *) prg_list_create ();
	od  = (Prg_List *) prg_list_create ();
	odd = (Prg_List *) prg_list_create ();

	code = (Prg_List *) prg_list_create ();
	prg_list_strings_append (code,
		"nlpg_begsim ();",
		PRGC_NIL);

	xcode = (Prg_List *) prg_list_create ();
	prg_list_strings_append (xcode,
		"nlpg_type = op_intrpt_type ();",
		"if (nlpg_type == OPC_INTRPT_SELF)",
		"\tnlpg_send ();",
		"else if (nlpg_type == OPC_INTRPT_STRM)",
		"\tnlpg_recv ();",
		"else if (nlpg_type == OPC_INTRPT_ENDSIM)",
		"\t{",
		"\tprintf (\"NLPG END t=%.17g\\n\", op_sim_time ());",
		"\tfflush (stdout);",
		"\t}",
		PRGC_NIL);

	init = Ema_Object_Create (M, OBJ_PR_STATE);
	Ema_Object_Attr_Set (M, init,
		"name",			COMP_CONTENTS,	"INIT",
		"Enter Execs",	COMP_CONTENTS,	code,
		/* MEASURED 2026-12-22 (NLFDmk.em.c): the toggle ENABLED is FORCED. */
		"status",		COMP_TOGGLE,	EMAC_ENABLED,	/* forced */
		"position",		COMP_CONTENTS,	pr_position (100.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	check ("INIT state");

	idle = Ema_Object_Create (M, OBJ_PR_STATE);
	Ema_Object_Attr_Set (M, idle,
		"name",			COMP_CONTENTS,	"IDLE",
		"Exit Execs",	COMP_CONTENTS,	xcode,
		"status",		COMP_TOGGLE,	EMAC_DISABLED,	/* unforced */
		"position",		COMP_CONTENTS,	pr_position (300.0, 100.0),
		"initial",		COMP_TOGGLE,	EMAC_DISABLED,
		EMAC_EOL);
	check ("IDLE state");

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
	check ("transition");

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
	check ("self transition");

	Ema_Model_Attr_Set (M,
		"state vars",			COMP_CONTENTS,	sv,
		"temp vars",			COMP_CONTENTS,	tv,
		"header block",			COMP_CONTENTS,	hb,
		"function block",		COMP_CONTENTS,	fb,
		"diag block",			COMP_CONTENTS,	db,
		"termination block",	COMP_CONTENTS,	tb,
		EMAC_EOL);
	check ("code blocks");

	Ema_Model_Attr_Set (M,
		"child processes",		COMP_CONTENTS,	cp,
		"model comments",		COMP_CONTENTS,	mc,
		"ext fileset",			COMP_CONTENTS,	ef,
		"packet formats",		COMP_CONTENTS,	pf,
		"simulation attributes",COMP_INTENDED,	EMAC_DISABLED,
		"ODB labels",			COMP_CONTENTS,	od,
		EMAC_EOL);
	check ("model attrs");

	Ema_Model_Attr_Set (M,
		"ODB labels descriptions",			COMP_CONTENTS,	odd,
		"code language",					COMP_CONTENTS,	"C",
		"temp vars in diagnostic block",	COMP_TOGGLE,	EMAC_ENABLED,
		"temp vars in termination block",	COMP_TOGGLE,	EMAC_ENABLED,
		EMAC_EOL);
	check ("model attrs 2");

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlpg: process write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlpg: wrote %s.pr.m\n", out_base);
	return 1;
	}

/* --------------------------------------------------------------- the node */

static int
write_node_model (const char* out_base, const char* proc, int cfg)
	{
	EmaT_Object_Id	pr, rx, rxca, rxch, tx, txca, txch, s0, s1;
	Prg_List*		comments;
	Prg_List*		keywords;

	M = Ema_Model_Create (MOD_NODE);

	pr = Ema_Object_Create (M, OBJ_ND_PROCESSOR);
	Ema_Object_Attr_Set (M, pr,
		"name",				COMP_CONTENTS,	"pr",
		"process model",	COMP_CONTENTS,	(char *) proc,
		"begsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"endsim intrpt",	COMP_TOGGLE,	EMAC_ENABLED,
		"position",			COMP_CONTENTS,	nd_position (108.0, 62.0),
		EMAC_EOL);
	check ("processor");

	/* receiver channel */
	rxch = Ema_Object_Create (M, OBJ_ND_RA_RXCH);
	Ema_Object_Attr_Set (M, rxch,
		"data rate",		COMP_CONTENTS,	cfg_rate [cfg],
		"packet formats",	COMP_CONTENTS,	"unformatted",
		"bandwidth",		COMP_CONTENTS,	cfg_bw_khz [cfg],
		"min frequency",	COMP_CONTENTS,	cfg_fmhz [cfg],
		EMAC_EOL);
	check ("rx channel");
	if (cfg_pg [cfg] == 0)
		{
		Ema_Object_Attr_Set (M, rxch,
			"processing gain",	COMP_TOGGLE,	EMAC_DISABLED,
			"processing gain",	COMP_CONTENTS,	(double) -1e+100,
			EMAC_EOL);
		check ("rx channel processing gain (disabled)");
		}
	else if (cfg_pg [cfg] == 2)
		{
		Ema_Object_Attr_Set (M, rxch,
			"processing gain",	COMP_TOGGLE,	EMAC_ENABLED,
			"processing gain",	COMP_CONTENTS,	(double) 3.0,
			EMAC_EOL);
		check ("rx channel processing gain (enabled)");
		}
	rxca = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	Ema_Object_Attr_Set (M, rxca,
		"count",			COMP_CONTENTS,				1,
		"list",				COMP_ARRAY_CONTENTS (0),	rxch,
		EMAC_EOL);
	check ("rx channel list");

	rx = Ema_Object_Create (M, OBJ_ND_RA_RX);
	Ema_Object_Attr_Set (M, rx,
		"name",				COMP_CONTENTS,	"rr_0",
		"channel",			COMP_CONTENTS,	rxca,
		"modulation",		COMP_CONTENTS,	"bpsk",
		"ecc threshold",	COMP_CONTENTS,	(double) 1.0,
		"position",			COMP_CONTENTS,	nd_position (62.0, 154.0),
		EMAC_EOL);
	check ("radio receiver");

	/* transmitter channel */
	txch = Ema_Object_Create (M, OBJ_ND_RA_TXCH);
	Ema_Object_Attr_Set (M, txch,
		"data rate",		COMP_CONTENTS,	cfg_rate [cfg],
		"packet formats",	COMP_CONTENTS,	"unformatted",
		"bandwidth",		COMP_CONTENTS,	cfg_bw_khz [cfg],
		"min frequency",	COMP_CONTENTS,	cfg_fmhz [cfg],
		"power",			COMP_CONTENTS,	(double) 1.0e-12,
		EMAC_EOL);
	check ("tx channel");
	txca = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);
	Ema_Object_Attr_Set (M, txca,
		"count",			COMP_CONTENTS,				1,
		"list",				COMP_ARRAY_CONTENTS (0),	txch,
		EMAC_EOL);
	check ("tx channel list");

	tx = Ema_Object_Create (M, OBJ_ND_RA_TX);
	Ema_Object_Attr_Set (M, tx,
		"name",				COMP_CONTENTS,	"rt_0",
		"channel",			COMP_CONTENTS,	txca,
		"modulation",		COMP_CONTENTS,	"bpsk",
		"position",			COMP_CONTENTS,	nd_position (154.0, 154.0),
		EMAC_EOL);
	check ("radio transmitter");

	/* rr_0 -> pr, pr -> rt_0, as comm_station_adv's strm_0 and strm_1 */
	s0 = Ema_Object_Create (M, OBJ_ND_STRM);
	Ema_Object_Attr_Set (M, s0,
		"name",				COMP_CONTENTS,				"strm_0",
		"src stream",		COMP_CONTENTS,				0,
		"dest stream",		COMP_CONTENTS,				0,
		"intrpt method",	COMP_CONTENTS,				1,
		"src module",		COMP_CONTENTS,				rx,
		"dest module",		COMP_CONTENTS,				pr,
		"path",				COMP_ARRAY_CONTENTS (0),	nd_position (57.0, 141.0),
		"path",				COMP_ARRAY_CONTENTS (1),	nd_position (57.0, 56.0),
		"path",				COMP_ARRAY_CONTENTS (2),	nd_position (95.0, 56.0),
		EMAC_EOL);
	check ("stream rx -> pr");

	s1 = Ema_Object_Create (M, OBJ_ND_STRM);
	Ema_Object_Attr_Set (M, s1,
		"name",				COMP_CONTENTS,				"strm_1",
		"src stream",		COMP_CONTENTS,				0,
		"dest stream",		COMP_CONTENTS,				0,
		"intrpt method",	COMP_CONTENTS,				1,
		"src module",		COMP_CONTENTS,				pr,
		"dest module",		COMP_CONTENTS,				tx,
		"path",				COMP_ARRAY_CONTENTS (0),	nd_position (120.0, 63.0),
		"path",				COMP_ARRAY_CONTENTS (1),	nd_position (157.0, 63.0),
		"path",				COMP_ARRAY_CONTENTS (2),	nd_position (157.0, 141.0),
		EMAC_EOL);
	check ("stream pr -> tx");

	comments = (Prg_List *) prg_list_create ();
	prg_list_strings_append (comments, "netlab processing-gain probe node (W29).", PRGC_NIL);
	keywords = (Prg_List *) prg_list_create ();
	prg_list_strings_append (keywords, "node", "netlab", PRGC_NIL);

	Ema_Model_Attr_Set (M,
		"model comments",	COMP_CONTENTS,	comments,
		"keywords",			COMP_CONTENTS,	keywords,
		"fixed icon",		COMP_CONTENTS,	"node",
		"tooltip",			COMP_CONTENTS,	"netlab processing-gain probe",
		"doc file",			COMP_CONTENTS,	"nt_node",
		EMAC_EOL);
	check ("node model attrs");

	if (Ema_Model_Write (M, (char *) out_base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlpg: node write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlpg: wrote %s.nd.m (cfg %d: bandwidth %g kHz, data rate %g, min frequency %g, pg mode %d)\n",
		out_base, cfg, cfg_bw_khz [cfg], cfg_rate [cfg], cfg_fmhz [cfg], cfg_pg [cfg]);
	return 1;
	}

/* ------------------------------------------------------------ the network */

static int
write_network (const char* base)
	{
	EmaT_Object_Id	top, topview, sub, subview, nd;
	Prg_List*		e1;
	Prg_List*		e2;
	Prg_List*		e3;
	int				cfg, r;
	char			name [32], model [64];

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
	check ("lab subnet");

	for (cfg = 1; cfg <= NLPG_NCFG; cfg++)
		for (r = 0; r < 2; r++)
			{
			sprintf (name, "pg%d%s", cfg, r ? "r" : "");
			sprintf (model, "%s%dN", base, cfg);
			nd = Ema_Object_Create (M, OBJ_NT_NODE_FIXED);
			/* the pair at one point: every reception is at distance 0 */
			Ema_Object_Attr_Set (M, nd,
				"name",			COMP_CONTENTS,	name,
				"model",		COMP_CONTENTS,	model,
				"x position",	COMP_CONTENTS,	(double) (12 * cfg),
				"y position",	COMP_CONTENTS,	(double) 50,
				"subnet",		COMP_CONTENTS,	sub,
				EMAC_EOL);
			check (name);
			}

	e1 = (Prg_List *) prg_list_create ();
	e2 = (Prg_List *) prg_list_create ();
	e3 = (Prg_List *) prg_list_create ();
	Ema_Model_Attr_Set (M,
		"ext fileset",		COMP_CONTENTS,	e1,
		"keywords list",	COMP_CONTENTS,	e2,
		"view subnet",		COMP_CONTENTS,	sub,
		"view index list",	COMP_CONTENTS,	e3,
		EMAC_EOL);
	check ("network attrs");

	if (Ema_Model_Write (M, (char *) base) == EMAC_COMPCODE_FAILURE)
		{
		printf ("nlpg: network write failed: %s\n", EmaS_Error_Condition);
		return 0;
		}
	printf ("nlpg: wrote network '%s'\n", base);
	return 1;
	}

int
main (int argc, char* argv [])
	{
	char	base [64], proc [80], node [80];
	int		cfg;

	if (argc < 2)
		{
		printf ("usage: NLPGmk.em.x <base>\n");
		return 1;
		}
	Ema_Init (EMAC_MODE_ERR_PRINT, 0, (char **) 0);

	strcpy (base, argv [1]);
	sprintf (proc, "%sP", base);

	if (!write_probe_process (proc))		return 1;
	for (cfg = 1; cfg <= NLPG_NCFG; cfg++)
		{
		sprintf (node, "%s%dN", base, cfg);
		if (!write_node_model (node, proc, cfg))	return 1;
		}
	if (!write_network (base))				return 1;
	printf ("nlpg: ALL WRITTEN\n");
	return 0;
	}
