/* The K6 structure-field and model-mutex probe, run against OUR kernel.
 *
 * PROVENANCE: ours. The function block and the begsim code below are
 * sim/tools/opnet/probes/k6-struct-fields/nlsx_fb.c and nlsx_code.c, which NLSXmk.em.c carries as
 * string lists into the reference's process model, unchanged (the `myname'/`pa' guard aside: here
 * one process runs it). What the reference printed is run.txt beside the probe, and
 * test_k6_struct_fields.cpp compares this file's output with that, line for line.
 *
 * printf goes to a buffer instead of stdout, which is the only thing redefined. */
#include <opnet.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "k6_struct_probe.h"

static char*	k6_buf;
static int		k6_cap;
static int		k6_len;

static int
k6_printf (const char* fmt, ...)
	{
	va_list	ap;
	int		n;

	if (k6_buf == NULL || k6_len >= k6_cap - 1) return 0;
	va_start (ap, fmt);
	n = vsnprintf (k6_buf + k6_len, (size_t) (k6_cap - k6_len), fmt, ap);
	va_end (ap);
	if (n > 0) k6_len += (n < k6_cap - k6_len) ? n : k6_cap - k6_len - 1;
	return n;
	}

#define printf	k6_printf
#define fflush(s)	((void) 0)

typedef struct { int retry; int seq; } NlsxT_Hdr;
static int nlsx_copies = 0;
static int nlsx_frees = 0;

static void *
nlsx_copy (void * org, size_t size)
	{
	void *	p;
	nlsx_copies++;
	p = op_prg_mem_alloc (size);
	memcpy (p, org, size);
	return p;
	}

static void
nlsx_free (void * p)
	{
	nlsx_frees++;
	op_prg_mem_free (p);
	}

static NlsxT_Hdr *
nlsx_hdr (int seq)
	{
	NlsxT_Hdr *	h;
	h = (NlsxT_Hdr *) op_prg_mem_alloc (sizeof (NlsxT_Hdr));
	h->retry = 0;
	h->seq = seq;
	return h;
	}

void
k6_struct_probe (char* buf, int cap)
	{
	PrgT_Mutex*		mx;
	int			idx;
	Packet*			pk; Packet* cp; Packet* un; Packet* pk2;
	NlsxT_Hdr*		h; NlsxT_Hdr* a; NlsxT_Hdr* c; NlsxT_Hdr* g;
	const NlsxT_Hdr*	ro;
	Compcode		rc; Compcode rc2;

	k6_buf = buf; k6_cap = cap; k6_len = 0;
	if (cap > 0) buf [0] = 0;
	nlsx_copies = 0; nlsx_frees = 0;
	printf ("NLSX START success=%d failure=%d\n", (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);
	mx = op_prg_mt_mutex_create (OPC_MT_MUTEX_READER_WRITER, 0, "NLSX Mutex");
	printf ("NLSX M: mutex_create nil=%d one=%d\n", (int) (mx == OPC_NIL), (int) (mx == (PrgT_Mutex *) 0x1));
	op_prg_mt_mutex_lock (mx, OPC_MT_MUTEX_LOCK_WRITER);
	op_prg_mt_mutex_unlock (mx);
	op_prg_mt_mutex_lock (mx, OPC_MT_MUTEX_LOCK_READER);
	op_prg_mt_mutex_unlock (mx);
	printf ("NLSX M: lock and unlock returned\n");
	idx = op_pk_name_to_index ("wlan_mac", "Wlan Header");
	pk = op_pk_create_fmt ("wlan_mac");
	printf ("NLSX F: index=%d fresh total_size=%d is_set=%d type=%d struct=%d\n", idx, (int) op_pk_total_size_get (pk),
		(int) op_pk_fd_is_set (pk, idx), (int) op_pk_fd_type (pk, idx), (int) OPC_FIELD_TYPE_STRUCT);
	h = nlsx_hdr (7);
	rc = op_pk_fd_set_ptr (pk, idx, h, OPC_FIELD_SIZE_UNCHANGED, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));
	printf ("NLSX S1: fd_set_ptr unchanged rc=%d total_size=%d is_set=%d copies=%d frees=%d\n", (int) rc,
		(int) op_pk_total_size_get (pk), (int) op_pk_fd_is_set (pk, idx), nlsx_copies, nlsx_frees);
	a = OPC_NIL;
	rc = op_pk_fd_access_ptr (pk, idx, (void **) &a);
	printf ("NLSX A1: access_ptr rc=%d same=%d seq=%d copies=%d\n", (int) rc, (int) (a == h), a ? a->seq : -1, nlsx_copies);
	cp = op_pk_copy (pk);
	printf ("NLSX C1: copy copies=%d frees=%d total_size=%d\n", nlsx_copies, nlsx_frees, (int) op_pk_total_size_get (cp));
	c = OPC_NIL;
	rc = op_pk_fd_access_ptr (cp, idx, (void **) &c);
	printf ("NLSX C2: access_ptr on the copy rc=%d same_as_orig=%d seq=%d\n", (int) rc, (int) (c == h), c ? c->seq : -1);
	if (c) c->retry = 1;
	printf ("NLSX C3: write through the copy orig_retry=%d copy_retry=%d\n", h->retry, c ? c->retry : -1);
	ro = OPC_NIL;
	rc = op_pk_fd_access_read_only_ptr (cp, idx, (const void **) &ro);
	printf ("NLSX R1: read_only_ptr rc=%d same_as_access=%d copies=%d\n", (int) rc, (int) (ro == c), nlsx_copies);
	g = OPC_NIL;
	rc = op_pk_fd_get_ptr (cp, idx, (void **) &g);
	printf ("NLSX G1: get_ptr rc=%d same_as_access=%d retry=%d copies=%d frees=%d is_set=%d total_size=%d\n", (int) rc,
		(int) (g == c), g ? g->retry : -1, nlsx_copies, nlsx_frees, (int) op_pk_fd_is_set (cp, idx), (int) op_pk_total_size_get (cp));
	op_pk_destroy (cp);
	printf ("NLSX D1: destroy of the got-from copy frees=%d\n", nlsx_frees);
	if (g) nlsx_free (g);
	un = op_pk_create (0);
	rc = op_pk_fd_set_ptr (un, 3, nlsx_hdr (9), 100, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));
	printf ("NLSX N1: numbered fd 3 size 100 rc=%d total_size=%d type=%d\n", (int) rc, (int) op_pk_total_size_get (un),
		(int) op_pk_fd_type (un, 3));
	op_pk_destroy (un);
	printf ("NLSX N2: destroy frees=%d\n", nlsx_frees);
	pk2 = op_pk_create_fmt ("wlan_mac");
	rc = op_pk_nfd_set_ptr (pk2, "Wlan Header", nlsx_hdr (11), nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));
	a = OPC_NIL;
	rc2 = op_pk_nfd_access (pk2, "Wlan Header", (void **) &a);
	printf ("NLSX P1: nfd_set_ptr rc=%d nfd_access rc=%d seq=%d type=%d total_size=%d\n", (int) rc, (int) rc2,
		a ? a->seq : -1, (int) op_pk_nfd_type (pk2, "Wlan Header"), (int) op_pk_total_size_get (pk2));
	g = OPC_NIL;
	rc = op_pk_nfd_get_ptr (pk2, "Wlan Header", (void **) &g);
	printf ("NLSX P2: nfd_get_ptr rc=%d same_as_access=%d is_set=%d copies=%d frees=%d\n", (int) rc, (int) (g == a),
		(int) op_pk_nfd_is_set (pk2, "Wlan Header"), nlsx_copies, nlsx_frees);
	if (g) nlsx_free (g);
	op_pk_destroy (pk2);
	rc = op_pk_fd_set_ptr (pk, idx, nlsx_hdr (13), OPC_FIELD_SIZE_UNCHANGED, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));
	printf ("NLSX O1: set over a set field rc=%d frees=%d\n", (int) rc, nlsx_frees);
	op_pk_destroy (pk);
	printf ("NLSX X1: destroy of the original frees=%d copies=%d\n", nlsx_frees, nlsx_copies);
	printf ("NLSX DONE\n");
	k6_buf = NULL;
	}
