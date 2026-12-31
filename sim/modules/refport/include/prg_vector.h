/* prg_vector.h -- the reference's prg vector, RECONSTRUCTED from reference usage.
 * See prg_types.h for the provenance of this whole family. Ours, not copied. */

#ifndef NETLAB_PRG_VECTOR_H_INCL_
#define NETLAB_PRG_VECTOR_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct PrgT_Vector      PrgT_Vector;

/* The element procedures' shapes are read off the functions the corpus passes:
 * ip_firewall.ex.c:294 declares `PrgT_Compcode ip_pix_vector_elem_destroy_dummy (void*)` and
 * :295 `void* ip_pix_vector_elem_copy_dummy (void*)`, and both are passed to prg_vector_create
 * with no cast. */
typedef PrgT_Compcode   (*PrgT_Vector_Destroy_Proc) (void* elem_ptr);
typedef void*           (*PrgT_Vector_Copy_Proc) (void* elem_ptr);

/* The kernel's HEAD is 0, the first index (kernel_include/prg_vector.h:30), and an insert at it
 * moves every element up one: tdma/tdma_config.pr.c:551 and tdma/tdma_vnc_child.pr.c:218 put a
 * slot first with it. Its TAIL is ULONG_MAX (:31), which the `int` position here receives as -1;
 * prg_vector_insert appends for it and for any position past the end. */
#define PRGC_VECTOR_INSERT_POS_HEAD     (0)
#define PRGC_VECTOR_INSERT_POS_TAIL     (-1)

extern PrgT_Vector*     prg_vector_create (int initial_capacity, PrgT_Vector_Destroy_Proc destroy_proc,
                                           PrgT_Vector_Copy_Proc copy_proc);
extern PrgT_Vector*     prg_vector_copy (const PrgT_Vector* vector_ptr);
/* The second argument says whether to run the destroy procedure over the elements; every site
 * passes OPC_FALSE or 0, so no reference code relies on the true branch. */
extern void             prg_vector_destroy (PrgT_Vector* vector_ptr, PrgT_Boolean destroy_elements);
extern int              prg_vector_size (const PrgT_Vector* vector_ptr);
extern void*            prg_vector_access (const PrgT_Vector* vector_ptr, int index);
extern PrgT_Compcode    prg_vector_append (PrgT_Vector* vector_ptr, void* elem);
extern PrgT_Compcode    prg_vector_insert (PrgT_Vector* vector_ptr, void* elem, int index);
extern PrgT_Compcode    prg_vector_set (PrgT_Vector* vector_ptr, void* elem, int index);
extern void*            prg_vector_remove (PrgT_Vector* vector_ptr, int index);
/* kernel_include/prg_vector.h:94-95: removes the element that is this pointer, keeping the order. */
extern PrgT_Compcode    prg_vector_find_and_remove (PrgT_Vector* vector_ptr, void* elem);
extern PrgT_Compcode    prg_vector_sort (PrgT_Vector* vector_ptr, PrgT_List_Compare_Proc compare_proc);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_VECTOR_H_INCL_ */
