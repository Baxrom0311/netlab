/* The K121/K2 ICI attribute probe, run against OUR kernel.
 *
 * PROVENANCE: ours. The function block and the begsim code below are
 * sim/tools/opnet/probes/k121-ici-struct/nlak_fb.c and nlak_code.c, which NLAKmk.em.c carries as
 * string lists into the reference's process model, unchanged. What is redefined: printf goes to
 * a buffer, NLAK_WHICH is the argument, and the processor's name -- which the reference reads
 * with op_ima_obj_attr_get -- is "pa", which the script harness's module is not called.
 * test_k121_ici_probe.cpp pins what this prints; once the reference has run the probe, its
 * run.txt beside NLAKmk.em.c is what the test compares with, line for line, as K6's does. */
#include <opnet.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "k121_ici_probe.h"

static char*	k121_buf;
static int		k121_cap;
static int		k121_len;

static int
k121_printf (const char* fmt, ...)
	{
	va_list	ap;
	int		n;

	if (k121_buf == NULL || k121_len >= k121_cap - 1) return 0;
	va_start (ap, fmt);
	n = vsnprintf (k121_buf + k121_len, (size_t) (k121_cap - k121_len), fmt, ap);
	va_end (ap);
	if (n > 0) k121_len += (n < k121_cap - k121_len) ? n : k121_cap - k121_len - 1;
	return n;
	}

/* The module's name, as the reference's processor `pa' would answer it. */
static Compcode
k121_name_get (Objid id, const char* attr, char* out)
	{
	(void) id;
	if (strcmp (attr, "name") != 0) return OPC_COMPCODE_FAILURE;
	strcpy (out, "pa");
	return OPC_COMPCODE_SUCCESS;
	}

#define printf	k121_printf
#define fflush(s)	((void) 0)
#define op_ima_obj_attr_get	k121_name_get

/* The sentinel's address must differ from anything a get can leave in p. A string-kind get
 * through the untyped op_ici_attr_get copies its bytes over p, and an empty string clears p's
 * low byte only (a defect of ours, finding K144); a sentinel whose address ends in 0x00 then
 * reads as untouched (our K10, seen 2026-12-25 after a relink moved it). Of two adjacent
 * bytes, at most one has an address ending in 0x00, so nlak_sentinel names the other. */
static char nlak_sentinel_area[2];
#define nlak_sentinel (nlak_sentinel_area[(((size_t) nlak_sentinel_area) & 0xff) == 0])
static int nlak_target = 0;
int ams_atm_DRP_sim_attr_get (int trace_active);
#define NLAK_DRP() ((int) ams_atm_DRP_sim_attr_get (OPC_FALSE))

void
k121_ici_probe (char which, char* buf, int cap)
	{
	const char		NLAK_WHICH = which;
	char			myname [128];
	Ici*			ici;
	void*			p;
	int			iv;
	double			dv;
	Compcode		rc; Compcode rc2;

	k121_buf = buf; k121_cap = cap; k121_len = 0;
	if (cap > 0) buf [0] = 0;
	myname[0] = '\0';
	op_ima_obj_attr_get (op_id_self (), "name", myname);
	if (strcmp (myname, "pa") == 0)
		{
		printf ("NLAK START which=%c success=%d failure=%d\n", NLAK_WHICH, (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);
		fflush (stdout);
		if (NLAK_WHICH == 's')
			{
			ici = op_ici_create ("ams_aal_handle");
			printf ("NLAK S0: ici_create ams_aal_handle nil=%d\n", (int) (ici == OPC_NIL));
			fflush (stdout);
			p = (void *) &nlak_sentinel;
			rc = op_ici_attr_get (ici, "sscop prohandle", &p);
			printf ("NLAK S1: unset structure, empty default: rc=%d untouched=%d nil=%d\n", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));
			fflush (stdout);
			rc = op_ici_attr_set (ici, "aal prohandle", (void *) &nlak_target);
			p = (void *) &nlak_sentinel;
			rc2 = op_ici_attr_get (ici, "aal prohandle", &p);
			printf ("NLAK S2: structure set then got: rc_set=%d rc_get=%d same=%d\n", (int) rc, (int) rc2, (int) (p == (void *) &nlak_target));
			fflush (stdout);
			iv = -7;
			rc = op_ici_attr_get (ici, "sscop connection exists", &iv);
			printf ("NLAK S3: unset integer, default 0: rc=%d value=%d\n", (int) rc, iv);
			fflush (stdout);
			op_ici_destroy (ici);
			}
		else if (NLAK_WHICH == 'i')
			{
			ici = op_ici_create ("atm_conn_ici");
			printf ("NLAK I0: ici_create atm_conn_ici nil=%d\n", (int) (ici == OPC_NIL));
			fflush (stdout);
			iv = -7;
			rc = op_ici_attr_get (ici, "primitive", &iv);
			printf ("NLAK I1: unset integer, default -1: rc=%d value=%d\n", (int) rc, iv);
			fflush (stdout);
			iv = -7;
			rc = op_ici_attr_get (ici, "payload type", &iv);
			printf ("NLAK I2: unset integer, empty default: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			op_ici_destroy (ici);
			}
		else if (NLAK_WHICH == 'd')
			{
			iv = (int) op_ima_sim_attr_exists ("ATM Dynamic Routing Protocol");
			printf ("NLAK D1: simulation attribute ATM Dynamic Routing Protocol exists=%d\n", iv);
			fflush (stdout);
			iv = NLAK_DRP ();
			printf ("NLAK D2: ams_atm_DRP_sim_attr_get=%d (0 distance vector, 1 explicit PNNI, 2 fast-mode PNNI)\n", iv);
			fflush (stdout);
			}
		else
			{
			ici = op_ici_create ("ip_encap_req_v4");
			printf ("NLAK K0: ici_create ip_encap_req_v4 nil=%d\n", (int) (ici == OPC_NIL));
			fflush (stdout);
			iv = -7;
			rc = op_ici_attr_get (ici, "dest_addr", &iv);
			printf ("NLAK K1: unset integer, empty default, ip_encap_req_v4 dest_addr: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			iv = -7;
			rc = op_ici_attr_get (ici, "multicast_major_port", &iv);
			printf ("NLAK K2: unset integer, empty default, ip_encap_req_v4 multicast_major_port: rc=%d untouched=%d value=%d\n", (int) rc, (int) (iv == -7), iv);
			fflush (stdout);
			iv = -7;
			rc = op_ici_attr_get (ici, "TTL", &iv);
			printf ("NLAK K3: unset integer, default 32: rc=%d value=%d\n", (int) rc, iv);
			fflush (stdout);
			op_ici_destroy (ici);
			ici = op_ici_create ("ip_encap_ind_v4");
			printf ("NLAK K4: ici_create ip_encap_ind_v4 nil=%d\n", (int) (ici == OPC_NIL));
			fflush (stdout);
			dv = -7.5;
			rc = op_ici_attr_get (ici, "iface_load", &dv);
			printf ("NLAK K5: unset double, empty default, ip_encap_ind_v4 iface_load: rc=%d untouched=%d value=%.17g\n", (int) rc, (int) (dv == -7.5), dv);
			fflush (stdout);
			rc = op_ici_attr_set (ici, "iface_speed", 1.5e6);
			dv = -7.5;
			rc2 = op_ici_attr_get (ici, "iface_speed", &dv);
			printf ("NLAK K6: double set then got: rc_set=%d rc_get=%d value=%.17g\n", (int) rc, (int) rc2, dv);
			fflush (stdout);
			iv = -7;
			rc = op_ici_attr_get (ici, "Type of Service", &iv);
			printf ("NLAK K7: unset integer, default 0: rc=%d value=%d\n", (int) rc, iv);
			fflush (stdout);
			op_ici_destroy (ici);
			ici = op_ici_create ("udp_command_inet");
			printf ("NLAK K8: ici_create udp_command_inet nil=%d\n", (int) (ici == OPC_NIL));
			fflush (stdout);
			p = (void *) &nlak_sentinel;
			rc = op_ici_attr_get (ici, "rem_addr", &p);
			printf ("NLAK K9: unset structure, empty default, udp_command_inet rem_addr: rc=%d untouched=%d nil=%d\n", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));
			fflush (stdout);
			p = (void *) &nlak_sentinel;
			rc = op_ici_attr_get (ici, "src_addr", &p);
			printf ("NLAK K10: unset structure, default OPC_NIL: rc=%d untouched=%d nil=%d\n", (int) rc, (int) (p == (void *) &nlak_sentinel), (int) (p == OPC_NIL));
			fflush (stdout);
			op_ici_destroy (ici);
			}
		printf ("NLAK DONE\n");
		}
	fflush (stdout);
	k121_buf = NULL;
	}
