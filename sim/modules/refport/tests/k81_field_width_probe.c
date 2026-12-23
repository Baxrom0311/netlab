/* The K81 field-width probe, run against OUR kernel.
 *
 * PROVENANCE: ours. The function block and the begsim code below are the process code of
 * sim/tools/opnet/probes/k81-field-width/NLFDmk.em.c, extracted from its string lists unchanged
 * (the `myname'/`pa' guard aside: here one process runs it). The reference ran the same text in
 * its VM on 2026-12-23; what it printed is run.txt beside the probe, and test_k81_field_width.cpp
 * compares this file's output with that, line for line.
 *
 * printf goes to a buffer instead of stdout, which is the only thing redefined. */
#include <opnet.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "k81_field_width_probe.h"

static char*	k81_buf;
static int		k81_cap;
static int		k81_len;

static int
k81_printf (const char* fmt, ...)
	{
	va_list	ap;
	int		n;

	if (k81_buf == NULL || k81_len >= k81_cap - 1) return 0;
	va_start (ap, fmt);
	n = vsnprintf (k81_buf + k81_len, (size_t) (k81_cap - k81_len), fmt, ap);
	va_end (ap);
	if (n > 0) k81_len += (n < k81_cap - k81_len) ? n : k81_cap - k81_len - 1;
	return n;
	}

#define printf	k81_printf
#define fflush(s)	((void) 0)

static void nlfd_hex (const char* tag, OpT_Int64 v);
static void nlfd_nfd64 (const char* tag, Packet* p, const char* fd, OpT_Int64 v);
static void nlfd_nfd32 (const char* tag, Packet* p, const char* fd, int v);

static void
nlfd_hex (const char* tag, OpT_Int64 v)
	{
	OpT_uInt64	u = (OpT_uInt64) v;
	FIN (nlfd_hex (tag, v));
	printf ("%s=0x%08x%08x", tag, (unsigned int) (u >> 32), (unsigned int) (u & 0xffffffffU));
	FOUT;
	}

static void
nlfd_nfd64 (const char* tag, Packet* p, const char* fd, OpT_Int64 v)
	{
	Compcode	rc1, rc2;
	OpT_Int64	back = 0x5a5a;
	FIN (nlfd_nfd64 (tag, p, fd, v));
	rc1 = op_pk_nfd_set_int64 (p, fd, v);
	rc2 = op_pk_nfd_get_int64 (p, fd, &back);
	printf ("NLFD %s: set_int64 %s rc=%d ", tag, fd, (int) rc1); nlfd_hex ("put", v);
	printf (" get rc=%d ", (int) rc2); nlfd_hex ("got", back);
	printf (" same=%d total_size=%d\n", (int) (back == v), (int) op_pk_total_size_get (p));
	fflush (stdout);
	FOUT;
	}

static void
nlfd_nfd32 (const char* tag, Packet* p, const char* fd, int v)
	{
	Compcode	rc1, rc2;
	int			back = 0x5a5a;
	FIN (nlfd_nfd32 (tag, p, fd, v));
	rc1 = op_pk_nfd_set_int32 (p, fd, v);
	rc2 = op_pk_nfd_get_int32 (p, fd, &back);
	printf ("NLFD %s: set_int32 %s rc=%d put=%d get rc=%d got=%d same=%d total_size=%d\n", tag, fd,
		(int) rc1, v, (int) rc2, back, (int) (back == v), (int) op_pk_total_size_get (p));
	fflush (stdout);
	FOUT;
	}

void
k81_field_width_probe (char* buf, int cap)
	{
	Packet*			fr; Packet* un;
	OpT_Int64		bid;
	OpT_Int64		v64;
	int			v32;
	Compcode		rc;

	k81_buf = buf; k81_cap = cap; k81_len = 0;
	if (cap > 0) buf [0] = 0;
	printf ("NLFD START success=%d failure=%d\n", (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);
	/* priority 32768 over address 0x0000ffff00000003, as bridge_dispatch_v2.pr.c:1610 composes it */
	bid = (OpT_Int64) (((OpT_uInt64) 0x8000ffffU << 32) | (OpT_uInt64) 3);
	fr = op_pk_create_fmt ("fddi_mac_fr");
	printf ("NLFD made fr=%d fresh total_size=%d\n", (int) (fr != OPC_NIL), (int) op_pk_total_size_get (fr));
	fflush (stdout);
	/* A: exactly what fddi_mac_v4.pr.c:1451 does */
	rc = op_pk_nfd_set (fr, "src_addr", bid);
	v64 = 0x5a5a;
	op_pk_nfd_get_int64 (fr, "src_addr", &v64);
	printf ("NLFD A: variadic set src_addr rc=%d ", (int) rc); nlfd_hex ("put", bid); printf (" "); nlfd_hex ("got", v64);
	printf (" same=%d is_set=%d total_size=%d\n", (int) (v64 == bid), (int) op_pk_nfd_is_set (fr, "src_addr"), (int) op_pk_total_size_get (fr));
	fflush (stdout);
	/* B: the typed form, at and past the 16-bit edges */
	nlfd_nfd64 ("B1", fr, "src_addr", (OpT_Int64) 32767);
	nlfd_nfd64 ("B2", fr, "src_addr", (OpT_Int64) 32768);
	nlfd_nfd64 ("B3", fr, "src_addr", (OpT_Int64) 65535);
	nlfd_nfd64 ("B4", fr, "src_addr", (OpT_Int64) 65536);
	nlfd_nfd64 ("B5", fr, "src_addr", (OpT_Int64) -40000);
	nlfd_nfd64 ("B6", fr, "src_addr", bid);
	nlfd_nfd64 ("B7", fr, "dest_addr", (OpT_Int64) -2);
	/* C: an `integer' field of 8 bits */
	nlfd_nfd32 ("C1", fr, "fc", 255);
	nlfd_nfd32 ("C2", fr, "fc", 256);
	nlfd_nfd32 ("C3", fr, "fc", 70000);
	nlfd_nfd32 ("C4", fr, "fc", -200);
	/* D: numbered fields of an unformatted packet, with an explicit size */
	un = op_pk_create (0);
	rc = op_pk_fd_set_int32 (un, 0, 300, 8);
	v32 = 0x5a5a; op_pk_fd_get_int32 (un, 0, &v32);
	printf ("NLFD D1: fd_set_int32 size 8 rc=%d put=300 got=%d total_size=%d\n", (int) rc, v32, (int) op_pk_total_size_get (un));
	rc = op_pk_fd_set_int64 (un, 1, bid, 16);
	v64 = 0x5a5a; op_pk_fd_get_int64 (un, 1, &v64);
	printf ("NLFD D2: fd_set_int64 size 16 rc=%d ", (int) rc); nlfd_hex ("put", bid); printf (" "); nlfd_hex ("got", v64);
	printf (" same=%d total_size=%d\n", (int) (v64 == bid), (int) op_pk_total_size_get (un));
	fflush (stdout);
	/* E: the 32-bit read of the int64 field that holds the wide value */
	op_pk_nfd_set_int64 (fr, "src_addr", bid);
	v32 = 0x5a5a;
	rc = op_pk_nfd_get_int32 (fr, "src_addr", &v32);
	printf ("NLFD E: get_int32 of src_addr rc=%d got=%d (0x%08x)\n", (int) rc, v32, (unsigned int) v32);
	printf ("NLFD DONE\n");
	/* Ours: the probe in the VM ended its run holding both packets; here they are returned. */
	op_pk_destroy (fr);
	op_pk_destroy (un);
	k81_buf = NULL;
	}
