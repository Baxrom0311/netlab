/* The unset-attribute probe, run against OUR kernel: the dry run that rule 10 of
 * ~/netlab-oracles/opnet/ema/README.md asks for before a process of ours is submitted to the
 * reference.
 *
 * PROVENANCE: ours. The function block and the begsim code are INCLUDED from
 * sim/tools/opnet/probes/unset-attrs/nlua_fb.c and nlua_code.c, the very files NLUAmk.em.c
 * carries as string lists into the reference's process model, so the two cannot drift. What is
 * redefined: printf goes to a buffer, NLUA_WHICH is the argument, and the processor's `name' --
 * which the reference reads with op_ima_obj_attr_get -- is "pa", which the script harness's
 * module is not called. Every other object attribute goes to our kernel. */
#include <opnet.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "nlua_probe.h"

static char*	nlua_buf;
static int		nlua_cap;
static int		nlua_len;

static int
nlua_printf (const char* fmt, ...)
	{
	va_list	ap;
	int		n;

	if (nlua_buf == NULL || nlua_len >= nlua_cap - 1) return 0;
	va_start (ap, fmt);
	n = vsnprintf (nlua_buf + nlua_len, (size_t) (nlua_cap - nlua_len), fmt, ap);
	va_end (ap);
	if (n > 0) nlua_len += (n < nlua_cap - nlua_len) ? n : nlua_cap - nlua_len - 1;
	return n;
	}

/* The module's name as the reference's processor `pa' would answer it; anything else is ours. */
static Compcode
nlua_obj_attr_get (Objid id, const char* attr, void* out)
	{
	if (strcmp (attr, "name") == 0)
		{
		strcpy ((char *) out, "pa");
		return OPC_COMPCODE_SUCCESS;
		}
	return op_ima_obj_attr_get (id, attr, out);
	}

#define printf	nlua_printf
#define fflush(s)	((void) 0)
#define op_ima_obj_attr_get	nlua_obj_attr_get

#include "nlua_fb.c"

void
nlua_probe (char which, char* buf, int cap)
	{
	const char		NLUA_WHICH = which;
	char			myname [128];
	Packet*			pk;
	Packet*			pk2;
	int			idx;
	OpT_Int64		lv;
	OpT_Packet_Id	pkid;
	Objid			oid;
	void*			p;
	int			iv;
	double			dv;
	Compcode		rc; Compcode rc2;

	nlua_buf = buf; nlua_cap = cap; nlua_len = 0;
	if (cap > 0) buf [0] = 0;
#include "nlua_code.c"
	(void) rc2; (void) dv; (void) p; (void) pk; (void) pk2; (void) idx; (void) lv; (void) pkid; (void) oid;
	}
