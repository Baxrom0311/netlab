/* Typed pointers handed to the kernel's untyped out-parameters, and typed procedures handed to its
 * structure-field procedure types, written the way the reference's own call sites write them: no
 * cast. C because the call sites are C and the covers that let them compile are C-only
 * (opnet.h, "Typed pointers handed to the kernel's untyped out-parameters").
 *
 * PROVENANCE: ours. Each call is the shape of a reference site, cited where it is made. */
#ifndef NETLAB_TESTS_TYPED_PTR_PROBE_H
#define NETLAB_TESTS_TYPED_PTR_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* What each step found; 1 is the reference's answer, 0 anything else, -1 not reached. */
typedef struct NltpT_Result
	{
	int	nfd_set_typed_procs;	/* op_pk_nfd_set_ptr with a typed copy and destroy procedure */
	int	nfd_get_typed;			/* op_pk_nfd_get_ptr into a typed pointer: the very struct */
	int	nfd_read_only_typed;	/* op_pk_nfd_access_read_only_ptr into a const typed pointer */
	int	fd_set_typed_procs;		/* op_pk_fd_set_ptr with the same procedures */
	int	fd_access_typed;		/* op_pk_fd_access_ptr into a typed pointer */
	int	fd_read_only_typed;		/* op_pk_fd_access_read_only_ptr into a const typed pointer */
	int	copy_called_typed;		/* op_pk_copy ran the typed copy procedure, once per field */
	int	fd_get_typed;			/* op_pk_fd_get_ptr into a typed pointer, on the copy */
	int	destroy_called_typed;	/* op_pk_destroy ran the typed destroy procedure */
	int	ici_get_typed;			/* op_ici_attr_get_ptr into a typed pointer */
	int	bin_insert_typed_old;	/* prg_bin_hash_table_item_insert's displaced item, typed */
	int	bin_insert_nil_old;		/* the same with PRGC_NIL for the out-parameter */
	int	str_insert_typed_old;	/* prg_string_hash_table_item_insert's displaced item, typed */
	} NltpT_Result;

/* Runs every step from a process's executive. Needs the packet format wlan_mac (its "Wlan Header"
 * is a structure field) and the ICI format inet_encap_req (its "dest_addr" a structure attribute). */
void nltp_typed_ptr_probe (NltpT_Result* res);

#if defined(__cplusplus)
}
#endif

#endif
