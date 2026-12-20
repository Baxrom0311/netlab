/* prg_mapping.h -- the reference's prg key-ordered mapping, RECONSTRUCTED from reference usage.
 * See prg_types.h for the provenance of this whole family. Ours, not copied. */

#ifndef NETLAB_PRG_MAPPING_H_INCL_
#define NETLAB_PRG_MAPPING_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct PrgT_Mapping         PrgT_Mapping;
typedef PrgT_Mapping*               PrgT_Mapping_Handle;

/* The three procedures a mapping is built from, read off atm/ams_atm_support_v3.ex.c:1652-1686:
 * `static void* ams_atm_call_mapping_kov_proc (void* v)` returns the address of the key INSIDE
 * the value -- which is why the mapping stores values and is searched by key pointer -- and
 * `static int ams_atm_call_mapping_lessthan_proc (void* va, void* vb)` orders two keys. */
typedef void*   (*PrgT_Mapping_Key_Of_Value_Proc) (void* value_ptr);
typedef int     (*PrgT_Mapping_Key_Lessthan_Proc) (void* key_a_ptr, void* key_b_ptr);
typedef void    (*PrgT_Mapping_Value_Destroy_Proc) (void* value_ptr);

extern PrgT_Mapping_Handle  prg_mapping_create (PrgT_Mapping_Key_Of_Value_Proc kov_proc,
                                                PrgT_Mapping_Key_Lessthan_Proc lessthan_proc,
                                                PrgT_Mapping_Value_Destroy_Proc destroy_proc);
extern void                 prg_mapping_destroy (PrgT_Mapping_Handle mapping);
extern int                  prg_mapping_size (PrgT_Mapping_Handle mapping);
extern PrgT_Compcode        prg_mapping_value_add (PrgT_Mapping_Handle mapping, void* value_ptr);
extern void*                prg_mapping_value_get (PrgT_Mapping_Handle mapping, void* key_ptr);
extern void*                prg_mapping_value_remove (PrgT_Mapping_Handle mapping, void* value_ptr);
extern PrgT_Compcode        prg_mapping_key_remove (PrgT_Mapping_Handle mapping, void* key_ptr);

/* The iterator is state inside the handle, not a separate object: every one of the five
 * iterator procedures takes the handle alone. */
extern void                 prg_mapping_iterator_init (PrgT_Mapping_Handle mapping);
extern void                 prg_mapping_iterator_advance (PrgT_Mapping_Handle mapping);
extern PrgT_Boolean         prg_mapping_iterator_at_end (PrgT_Mapping_Handle mapping);
extern void*                prg_mapping_iterator_value_get (PrgT_Mapping_Handle mapping);
extern void*                prg_mapping_iterator_value_remove (PrgT_Mapping_Handle mapping);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_MAPPING_H_INCL_ */
