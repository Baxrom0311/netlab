/* prg_bin_hash.h -- the reference's prg binary-keyed hash table, RECONSTRUCTED from reference
 * usage. See prg_types.h for the provenance of this whole family. Ours, not copied. */

#ifndef NETLAB_PRG_BIN_HASH_H_INCL_
#define NETLAB_PRG_BIN_HASH_H_INCL_

#include <prg_types.h>
#include <prg_list_funcs.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct PrgT_Bin_Hash_Table      PrgT_Bin_Hash_Table;

/* Creation takes (log2 of the bucket count, key size in bytes). The second argument is the one
 * that matters: unlike the string table there is no terminator, so the table has to be told how
 * many bytes of the key to read -- `prg_bin_hash_table_create (GNAC_ACE_SERVER_JOB_HTABLE_SIZE,
 * sizeof (int))` and `(LACPC_AGG_HASH_TBL_LOG_SIZE, key_length)`. */
extern PrgT_Bin_Hash_Table* prg_bin_hash_table_create (int size_log2, int key_size);
extern void                 prg_bin_hash_table_destroy (PrgT_Bin_Hash_Table* htable_ptr,
                                                        PrgT_Hash_Cell_Dealloc_Proc dealloc_proc);
extern PrgT_Compcode        prg_bin_hash_table_item_insert (PrgT_Bin_Hash_Table* htable_ptr,
                                                            const void* key, void* item,
                                                            void** old_item_ptr);
extern void*                prg_bin_hash_table_item_get (const PrgT_Bin_Hash_Table* htable_ptr,
                                                         const void* key);
extern void*                prg_bin_hash_table_item_remove (PrgT_Bin_Hash_Table* htable_ptr,
                                                            const void* key);
extern int                  prg_bin_hash_table_num_items_get (const PrgT_Bin_Hash_Table* htable_ptr);
/* Insertion order, for the reason given in prg_string_hash_funcs.h. */
extern PrgT_List*           prg_bin_hash_table_item_list_get (const PrgT_Bin_Hash_Table* htable_ptr);

#if defined(__cplusplus)
}
#endif

/* The fourth argument is `void ** old_value_ptr` in the kernel's own prototype
 * (kernel_include/prg_bin_hash.h:45-46), as above, and the reference's sites pass the address of
 * a typed pointer: h323/h323_mgr.pr.c:1045 passes `&old_conn_info`. GCC 14 and later refuse that;
 * the reference's compilers converted it. The cover converts the out-parameter alone, in C only,
 * for the reason opnet.h gives at "Typed pointers handed to the kernel's untyped out-parameters". */
#if !defined(__cplusplus)
#define prg_bin_hash_table_item_insert(htable_ptr, key, item, old_item_ptr) \
    (prg_bin_hash_table_item_insert) ((htable_ptr), (key), (item), (void**) (old_item_ptr))
/* The same for the destroy procedure, `void (*) (void * item)` in the kernel
 * (kernel_include/prg_bin_hash.h:27, :37-38): h323/h323_mgr.pr.c:1941 hands it op_ici_destroy,
 * which takes an Ici*. */
#define prg_bin_hash_table_destroy(htable_ptr, dealloc_proc) \
    (prg_bin_hash_table_destroy) ((htable_ptr), (PrgT_Hash_Cell_Dealloc_Proc) (dealloc_proc))
#endif

#endif /* NETLAB_PRG_BIN_HASH_H_INCL_ */
