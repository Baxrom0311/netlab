/* igrp_struct.c -- the reference's IgrpT_Rte_Update_Set (ref/include/igrp.h:150-168) read,
 * built, copied and freed in C, where the reference's headers are its own layout authority, for
 * tests/test_igrp_model.cpp, which carries one in igrp_message's structure field as the model
 * does. The model's own procedures for this are static in ref/src/igrp.pr.c.
 *
 * PROVENANCE: ours. Nothing is copied from the reference; the field names are its header's. */
#include <opnet.h>

/* The reference's headers declare without prototypes (ip_dgram_sup.h:284, llm_support.h:208,
 * udp_dgram_sup.h:41, oms_basetraf_ext.h:337, reached through the IP headers below), which Clang's
 * -Wpedantic refuses in a file of ours; as src/ip_rte_bridge.c does, only around those headers. */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wstrict-prototypes"
#endif
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_cmn_rte_table.h>
#include <igrp.h>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "igrp_struct.h"

int
netlab_igrp_updates_count (const void* set)
	{
	const IgrpT_Rte_Update_Set* s = (const IgrpT_Rte_Update_Set*) set;
	if (s->num_updates < 0 || (s->num_updates > 0 && s->update_array == OPC_NIL))
		return -1;
	return s->num_updates;
	}

void
netlab_igrp_update_read (const void* set, int i, unsigned int* dest, double values[5], int* hopcount)
	{
	const IgrpT_Rte_Update* u = &((const IgrpT_Rte_Update_Set*) set)->update_array [i];
	*dest = (unsigned int) u->dest_net_addr;
	values [0] = u->delay;
	values [1] = u->bandwidth;
	values [2] = u->mtu;
	values [3] = u->reliability;
	values [4] = u->load;
	*hopcount = u->hopcount;
	}

/* As the model's own igrp_rte_update_set_create does (ref/src/igrp.pr.c:2326-2345): the set and
 * its array from op_prg_mem_alloc, so that igrp_rte_update_set_destroy frees both. */
void*
netlab_igrp_updates_create (int n)
	{
	IgrpT_Rte_Update_Set* s = (IgrpT_Rte_Update_Set*) op_prg_mem_alloc (sizeof (IgrpT_Rte_Update_Set));
	s->num_updates = n;
	s->update_array = (IgrpT_Rte_Update*) op_prg_mem_alloc ((size_t) (n > 0 ? n : 1) * sizeof (IgrpT_Rte_Update));
	return s;
	}

void
netlab_igrp_update_write (void* set, int i, unsigned int dest, const double values[5], int hopcount)
	{
	IgrpT_Rte_Update* u = &((IgrpT_Rte_Update_Set*) set)->update_array [i];
	u->dest_net_addr = (IpT_Address) dest;
	u->delay = values [0];
	u->bandwidth = values [1];
	u->mtu = values [2];
	u->reliability = values [3];
	u->load = values [4];
	u->hopcount = hopcount;
	}

/* As igrp_rte_update_set_copy_create does (ref/src/igrp.pr.c:2265-2292): a new set of the same
 * updates, the address copied as an address. Of the signature packet::StructRef::CopyProc
 * calls. */
void*
netlab_igrp_updates_copy (void* set, size_t size)
	{
	const IgrpT_Rte_Update_Set* s = (const IgrpT_Rte_Update_Set*) set;
	IgrpT_Rte_Update_Set* c = (IgrpT_Rte_Update_Set*) netlab_igrp_updates_create (s->num_updates);
	int i;
	(void) size;
	for (i = 0; i < s->num_updates; i++)
		{
		c->update_array [i] = s->update_array [i];
		c->update_array [i].dest_net_addr = ip_address_copy (s->update_array [i].dest_net_addr);
		}
	return c;
	}

/* As igrp_rte_update_set_destroy does with what igrp_rte_update_set_create made (ref/src/
 * igrp.pr.c:2297-2322), for a caller that is not the model: a test. */
void
netlab_igrp_updates_destroy (void* set)
	{
	IgrpT_Rte_Update_Set* s = (IgrpT_Rte_Update_Set*) set;
	if (s == OPC_NIL)
		return;
	op_prg_mem_free (s->update_array);
	op_prg_mem_free (s);
	}
