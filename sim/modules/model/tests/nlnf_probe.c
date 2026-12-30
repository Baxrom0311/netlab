/* The node and link failure probe, run against OUR kernel: the dry run that rule 10 of
 * ~/netlab-oracles/opnet/ema/README.md asks for before a process of ours is submitted to the
 * reference, and the "ours" half of every line the probe prints.
 *
 * PROVENANCE: ours. The function block and the two executives are INCLUDED from
 * sim/tools/opnet/probes/node-link-fail/nlnf_fb.c, nlnf_init.c and nlnf_exit.c, the very files
 * NLNFmk.em.c carries as string lists into the reference's process model, so the two cannot drift.
 * What is redefined: printf goes to a buffer, and NLNF_WHICH is a variable rather than the
 * generator's #define. */
#include <opnet.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "nlnf_probe.h"

static char*	nlnf_buf;
static int		nlnf_cap;
static int		nlnf_len;
static char		nlnf_which = 'k';

static int
nlnf_printf (const char* fmt, ...)
	{
	va_list	ap;
	int		n;

	if (nlnf_buf == NULL || nlnf_len >= nlnf_cap - 1) return 0;
	va_start (ap, fmt);
	n = vsnprintf (nlnf_buf + nlnf_len, (size_t) (nlnf_cap - nlnf_len), fmt, ap);
	va_end (ap);
	if (n > 0) nlnf_len += (n < nlnf_cap - nlnf_len) ? n : nlnf_cap - nlnf_len - 1;
	return n;
	}

#define printf		nlnf_printf
#define fflush(s)	((void) 0)
#define NLNF_WHICH	nlnf_which

#include "nlnf_fb.c"

void
nlnf_probe_reset (char which, char* buf, int cap)
	{
	nlnf_which = which;
	nlnf_buf = buf;
	nlnf_cap = cap;
	nlnf_len = 0;
	if (cap > 0) buf [0] = '\0';
	nlnf_guard = 0;
	nlnf_d = -1.0;
	nlnf_x = -1.0;
	nlnf_rise = -1.0;
	nlnf_fall = -1.0;
	nlnf_planned = 0;
	}

void
nlnf_probe_init (void)
	{
	int			itype, icode;
	char		myname [128];
	char		ndname [128];
	Objid		me, nd, peer;
	Packet*		pk;

#include "nlnf_init.c"
	(void) itype; (void) icode; (void) pk;
	}

void
nlnf_probe_exit (void)
	{
	int			itype, icode;
	char		myname [128];
	char		ndname [128];
	Objid		me, nd, peer;
	Packet*		pk;

#include "nlnf_exit.c"
	}
