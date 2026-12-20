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

#endif /* NETLAB_PRG_BIN_HASH_H_INCL_ */
