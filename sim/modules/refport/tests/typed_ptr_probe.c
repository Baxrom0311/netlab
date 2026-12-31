/* See typed_ptr_probe.h. PROVENANCE: ours.
 *
 * Nothing below casts a pointer it hands the kernel. Before the covers, GCC 14 and later refused
 * to compile every call marked TYPED; that is what this file being in the build tests first, and
 * test_typed_ptr_probe.cpp then asserts that each call does what the untyped one does. */
#include <opnet.h>
#include <string.h>

#include "typed_ptr_probe.h"

typedef struct NltpT_Hdr
	{
	int	seq;
	int	retry;
	} NltpT_Hdr;

static int	nltp_copies;
static int	nltp_frees;

/* The shape of docsis_msg_mac_hdr_copy and docsis_msg_mac_hdr_dealloc
 * (include/docsis_msg_support.h:34-38): typed, and the copy takes no size. */
static NltpT_Hdr*
nltp_hdr_copy (NltpT_Hdr* org_ptr)
	{
	NltpT_Hdr*	p;

	nltp_copies++;
	p = (NltpT_Hdr*) op_prg_mem_alloc (sizeof (NltpT_Hdr));
	*p = *org_ptr;
	return p;
	}

static void
nltp_hdr_dealloc (NltpT_Hdr* hdr_ptr)
	{
	nltp_frees++;
	op_prg_mem_free (hdr_ptr);
	}

static NltpT_Hdr*
nltp_hdr (int seq)
	{
	NltpT_Hdr*	h;

	h = (NltpT_Hdr*) op_prg_mem_alloc (sizeof (NltpT_Hdr));
	h->seq = seq;
	h->retry = 0;
	return h;
	}

void
nltp_typed_ptr_probe (NltpT_Result* res)
	{
	Packet*					pk;
	Packet*					pk2;
	Packet*					cp;
	NltpT_Hdr*				h;
	NltpT_Hdr*				got;
	const NltpT_Hdr*		ro;
	Ici*					ici_ptr;
	NltpT_Hdr				d;
	PrgT_Bin_Hash_Table*	bin_table;
	PrgT_String_Hash_Table*	str_table;
	NltpT_Hdr				first;
	NltpT_Hdr				second;
	NltpT_Hdr*				old_hdr;
	int						key;
	int						idx;

	memset (res, 0xff, sizeof (*res));		/* every step -1 until reached */
	nltp_copies = 0;
	nltp_frees = 0;

	/* docsis/docsis_cm.pr.c:413-414's shape, by name. TYPED: the two procedures. */
	pk = op_pk_create_fmt ("wlan_mac");
	h = nltp_hdr (11);
	res->nfd_set_typed_procs = op_pk_nfd_set_ptr (pk, "Wlan Header", h, nltp_hdr_copy, nltp_hdr_dealloc,
		sizeof (NltpT_Hdr)) == OPC_COMPCODE_SUCCESS;

	/* tdma/tdma_mac.pr.c:765 and gdc/gdc_server.pr.c:641. TYPED: &got. The get takes the struct
	 * out of the packet, so the same struct comes back and no copy is made. */
	ro = OPC_NIL;
	res->nfd_read_only_typed = op_pk_nfd_access_read_only_ptr (pk, "Wlan Header", &ro) == OPC_COMPCODE_SUCCESS &&
		ro == h && ro->seq == 11;
	got = OPC_NIL;
	res->nfd_get_typed = op_pk_nfd_get_ptr (pk, "Wlan Header", &got) == OPC_COMPCODE_SUCCESS && got == h &&
		got->seq == 11 && nltp_copies == 0;
	if (got != OPC_NIL) nltp_hdr_dealloc (got);
	op_pk_destroy (pk);

	/* The same by index (docsis_cm.pr.c:413 is the indexed form). */
	pk2 = op_pk_create_fmt ("wlan_mac");
	idx = op_pk_name_to_index ("wlan_mac", "Wlan Header");
	h = nltp_hdr (13);
	res->fd_set_typed_procs = op_pk_fd_set_ptr (pk2, idx, h, OPC_FIELD_SIZE_UNCHANGED, nltp_hdr_copy,
		nltp_hdr_dealloc, sizeof (NltpT_Hdr)) == OPC_COMPCODE_SUCCESS;
	got = OPC_NIL;
	res->fd_access_typed = op_pk_fd_access_ptr (pk2, idx, &got) == OPC_COMPCODE_SUCCESS && got == h;
	ro = OPC_NIL;
	res->fd_read_only_typed = op_pk_fd_access_read_only_ptr (pk2, idx, &ro) == OPC_COMPCODE_SUCCESS && ro == h;

	/* The copy goes through the typed copy procedure: one struct, a new one. */
	nltp_copies = 0;
	cp = op_pk_copy (pk2);
	got = OPC_NIL;
	(void) op_pk_fd_access_ptr (cp, idx, &got);
	res->copy_called_typed = nltp_copies == 1 && got != OPC_NIL && got != h && got->seq == 13;
	got = OPC_NIL;
	res->fd_get_typed = op_pk_fd_get_ptr (cp, idx, &got) == OPC_COMPCODE_SUCCESS && got != OPC_NIL && got != h &&
		got->seq == 13;
	if (got != OPC_NIL) nltp_hdr_dealloc (got);
	op_pk_destroy (cp);

	/* The destroy goes through the typed destroy procedure, once for the one set field. */
	nltp_frees = 0;
	op_pk_destroy (pk2);
	res->destroy_called_typed = nltp_frees == 1;

	/* gdc/gdc_client.pr.c:463 and ike/ike_dispatch.pr.c:633. TYPED: &got. */
	d.seq = 17;
	d.retry = 0;
	ici_ptr = op_ici_create ("inet_encap_req");
	got = OPC_NIL;
	res->ici_get_typed = ici_ptr != OPC_NIL &&
		op_ici_attr_set_ptr (ici_ptr, "dest_addr", &d) == OPC_COMPCODE_SUCCESS &&
		op_ici_attr_get_ptr (ici_ptr, "dest_addr", &got) == OPC_COMPCODE_SUCCESS && got == &d;
	if (ici_ptr != OPC_NIL) op_ici_destroy (ici_ptr);

	/* h323/h323_mgr.pr.c:1045. TYPED: &old_hdr. The second insert under one key displaces the
	 * first item and hands it back. */
	bin_table = prg_bin_hash_table_create (4, sizeof (int));
	key = 5060;
	first.seq = 1;
	second.seq = 2;
	old_hdr = &second;
	(void) prg_bin_hash_table_item_insert (bin_table, &key, &first, &old_hdr);
	res->bin_insert_typed_old = old_hdr == OPC_NIL;
	(void) prg_bin_hash_table_item_insert (bin_table, &key, &second, &old_hdr);
	res->bin_insert_typed_old = res->bin_insert_typed_old && old_hdr == &first &&
		prg_bin_hash_table_item_get (bin_table, &key) == &second;
	/* 802_15_4/802_15_4_mac.pr.c:878 passes PRGC_NIL for it. */
	key = 5061;
	(void) prg_bin_hash_table_item_insert (bin_table, &key, &first, PRGC_NIL);
	res->bin_insert_nil_old = prg_bin_hash_table_item_get (bin_table, &key) == &first;
	prg_bin_hash_table_destroy (bin_table, OPC_NIL);

	/* The string table's insert, the same way. TYPED: &old_hdr. */
	str_table = prg_string_hash_table_create (4, 16);
	old_hdr = &second;
	(void) prg_string_hash_table_item_insert (str_table, "h323", &first, &old_hdr);
	res->str_insert_typed_old = old_hdr == OPC_NIL;
	(void) prg_string_hash_table_item_insert (str_table, "h323", &second, &old_hdr);
	res->str_insert_typed_old = res->str_insert_typed_old && old_hdr == &first;
	prg_string_hash_table_free (str_table);
	}
