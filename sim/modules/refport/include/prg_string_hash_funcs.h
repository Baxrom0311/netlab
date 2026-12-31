/* prg_string_hash_funcs.h -- the reference's prg string-keyed hash table, RECONSTRUCTED from
 * reference usage. See prg_types.h for the provenance of this whole family. Ours, not copied. */

#ifndef NETLAB_PRG_STRING_HASH_FUNCS_H_INCL_
#define NETLAB_PRG_STRING_HASH_FUNCS_H_INCL_

#include <prg_types.h>
#include <prg_list_funcs.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* Opaque: every one of the 537 occurrences is through a pointer, and the eleven model headers
 * that name the table do so as `typedef PrgT_String_Hash_Table IpT_Acl_Table;` and the like, so
 * nothing in the corpus needs its size. */
typedef struct PrgT_String_Hash_Table   PrgT_String_Hash_Table;

/* Creation takes (log2 of the bucket count, maximum key length): `prg_string_hash_table_create
 * (10, 256)` and `(100, 20)` both occur, and the second argument is always a string-length bound.
 * Neither is observable in behaviour here -- our table grows -- but both are kept because the
 * call sites pass them. */
extern PrgT_String_Hash_Table*  prg_string_hash_table_create (int size_log2, int max_key_length);
extern void                     prg_string_hash_table_free (PrgT_String_Hash_Table* htable_ptr);
extern void                     prg_string_hash_table_free_proc (PrgT_String_Hash_Table* htable_ptr,
                                                                 PrgT_Hash_Cell_Dealloc_Proc dealloc_proc);

/* Insert takes four arguments, the last an out-parameter that receives the item the key displaced
 * (159 model sites, all four-argument). */
extern PrgT_Compcode    prg_string_hash_table_item_insert (PrgT_String_Hash_Table* htable_ptr,
                                                           const char* key, void* item, void** old_item_ptr);
extern void*            prg_string_hash_table_item_get (const PrgT_String_Hash_Table* htable_ptr,
                                                        const char* key);
extern void*            prg_string_hash_table_item_remove (PrgT_String_Hash_Table* htable_ptr,
                                                           const char* key);
extern int              prg_string_hash_table_num_items_get (const PrgT_String_Hash_Table* htable_ptr);

/* The two list getters hand back a freshly created list of the keys or of the values. Their order
 * is INSERTION ORDER, not bucket order: this product's results must be bit-identical across
 * thread counts and partitionings, and 79 model sites walk the key list and act on what they
 * find, so a bucket-order walk would make the outcome depend on the hash function. */
extern PrgT_List*       prg_string_hash_table_keys_get (const PrgT_String_Hash_Table* htable_ptr);
extern PrgT_List*       prg_string_hash_table_values_get (const PrgT_String_Hash_Table* htable_ptr);

#if defined(__cplusplus)
}
#endif

/* The insert's out-parameter is `void **` in the kernel
 * (kernel_include/prg_string_hash_funcs.h:65-66), and a reference site may pass the address of a
 * typed pointer; converted in C only, as prg_bin_hash.h's insert is and for the reason opnet.h
 * gives at "Typed pointers handed to the kernel's untyped out-parameters". */
#if !defined(__cplusplus)
#define prg_string_hash_table_item_insert(htable_ptr, key, item, old_item_ptr) \
    (prg_string_hash_table_item_insert) ((htable_ptr), (key), (item), (void**) (old_item_ptr))
#endif

#endif /* NETLAB_PRG_STRING_HASH_FUNCS_H_INCL_ */
