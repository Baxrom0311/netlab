/* prg_list_funcs.h -- the reference's prg list procedures, RECONSTRUCTED from reference usage.
 * See prg_types.h for the provenance of this whole family, and for why PrgT_List has a real
 * layout rather than being opaque. Ours, not copied. */

#ifndef NETLAB_PRG_LIST_FUNCS_H_INCL_
#define NETLAB_PRG_LIST_FUNCS_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* Creation and lifetime. prg_list_create takes no arguments (145 sites); prg_list_init takes the
 * address of an embedded list (10 sites). destroy frees the list itself as well, clear does not:
 * `prg_list_clear` is followed by further use of the same list in the corpus and
 * `prg_list_destroy` never is. prg_list_free empties a list and frees its elements with
 * prg_mem_free, but not the list itself: the kernel's prg_list_funcs.h:31-32, "empty the list,
 * without deallocating the list itself" and "prg_list_clear (X, prg_mem_free) is equivalent to
 * prg_list_free" (src/prg_c_shim.cpp; finding K20, which corrected the reading that stood here).
 *
 * Their second arguments are NOT the same, which is easy to get wrong and was: clear takes an
 * element deallocator -- `prg_list_clear (lptr, prg_mem_free)` and `prg_list_clear (lptr,
 * PRGC_NIL)` both occur, as do 25 named Dm_ and dm_ destroy procedures -- while destroy takes a
 * flag. Across 63 files, 189 of the 190 second arguments to prg_list_destroy are 0, 1, OPC_TRUE,
 * OPC_FALSE, PRGC_TRUE, PRGC_FALSE, EtsC_True or EtsC_False, and nine of those sites comment it
 * "destroy contents also"; the one that is not spells it OPC_NIL, which is 0. No site passes a
 * procedure. So an element destroyed by prg_list_destroy goes to prg_mem_free, and a list whose
 * elements need more than that uses clear. */
extern PrgT_List*       prg_list_create (void);
extern void             prg_list_init (PrgT_List* list_ptr);
extern void             prg_list_destroy (PrgT_List* list_ptr, PrgT_Boolean destroy_contents);
extern void             prg_list_clear (PrgT_List* list_ptr, PrgT_List_Dealloc_Proc* dealloc_proc);
extern void             prg_list_free (PrgT_List* list_ptr);

/* Indexed access. The position is PRGC_LISTPOS_HEAD, PRGC_LISTPOS_TAIL or a 0-based index. */
extern int              prg_list_size (const PrgT_List* list_ptr);
extern PrgT_Compcode    prg_list_insert (PrgT_List* list_ptr, void* elem, int position);
extern void*            prg_list_access (const PrgT_List* list_ptr, int position);
extern void*            prg_list_remove (PrgT_List* list_ptr, int position);

/* Cell walk. 260 + 264 + 256 call sites of head_cell_get / cell_next_get / cell_data_get make this
 * the library's most used idiom by far, and the reason PrgT_List_Cell has to be a real type: the
 * cell pointer outlives the call and is handed back to prg_list_cell_remove. */
extern PrgT_List_Cell*  prg_list_head_cell_get (const PrgT_List* list_ptr);
extern PrgT_List_Cell*  prg_list_cell_next_get (const PrgT_List_Cell* cell_ptr);
extern void*            prg_list_cell_data_get (const PrgT_List_Cell* cell_ptr);
extern void*            prg_list_cell_remove (PrgT_List* list_ptr, PrgT_List_Cell* cell_ptr);

/* Ordering and search. prg_list_elem_find takes five arguments -- list, comparison, key, and two
 * out positions that bracket the run of equal elements (utilities/oms/oms_basetraf.ex.c:324 is the
 * only model site and its comment says so) -- and returns the first match or PRGC_NIL. */
extern PrgT_Compcode    prg_list_sort (PrgT_List* list_ptr, PrgT_List_Compare_Proc compare_proc);
extern PrgT_Compcode    prg_list_insert_sorted (PrgT_List* list_ptr, void* elem,
                                                PrgT_List_Compare_Proc compare_proc);
extern void*            prg_list_elem_find (const PrgT_List* list_ptr, PrgT_List_Compare_Proc compare_proc,
                                            const void* key, int* low_pos_ptr, int* high_pos_ptr);
/* Source first, destination second, which is settled rather than assumed: oms_bgutil.ex.c:12090
 * frees run_peak_flow_list and then calls `prg_list_elems_copy (&flow_peak_list,
 * &run_peak_flow_list)`, and ip_cmn_rte_table.ex.c:6829 creates an empty list and passes it
 * second. It is the same order as the kernel's op_prg_list_elems_copy. _merge and _join take it
 * too, for consistency; both occur only in design code, which is out of scope here, so usage does
 * not settle their order and neither has an implementation behind it. */
extern PrgT_Compcode    prg_list_elems_copy (const PrgT_List* from_list_ptr, PrgT_List* to_list_ptr);
extern PrgT_Compcode    prg_list_elems_merge (const PrgT_List* from_list_ptr, PrgT_List* to_list_ptr,
                                              PrgT_List_Compare_Proc compare_proc);
extern PrgT_Compcode    prg_list_join (PrgT_List* from_list_ptr, PrgT_List* to_list_ptr);
extern PrgT_Boolean     prg_list_insert_tail_unique (PrgT_List* list_ptr, void* elem,
                                                     PrgT_List_Equal_Proc equal_proc);
extern PrgT_Boolean     prg_list_insert_unique (PrgT_List* list_ptr, void* elem,
                                                PrgT_List_Equal_Proc equal_proc);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_LIST_FUNCS_H_INCL_ */
