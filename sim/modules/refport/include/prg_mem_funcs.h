/* prg_mem_funcs.h -- the reference's prg memory procedures, RECONSTRUCTED from reference usage.
 * See prg_types.h for the provenance of this whole family. Ours, not copied. */

#ifndef NETLAB_PRG_MEM_FUNCS_H_INCL_
#define NETLAB_PRG_MEM_FUNCS_H_INCL_

#include <prg_types.h>
#include <opnet.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* Plain heap. prg_mem_alloc zeroes, like the kernel's op_prg_mem_alloc: model code relies on it,
 * e.g. ip_cmn_rte_table.ex.c builds a table and tests members it never wrote. */
extern void*    prg_mem_alloc (size_t size);
extern void*    prg_mem_realloc (void* ptr, size_t size);
extern void     prg_mem_free (void* ptr);
/* SOURCE FIRST: prg_mem_funcs.h:71 of the reference's kernel headers is
 * `prg_mem_copy (void * from_ptr, void * to_ptr, size_t size)`. Until 2026-12-22 this line and its
 * definition had the destination first, so every reference caller copied the wrong way (K65). */
extern void     prg_mem_copy (void* from_ptr, void* to_ptr, size_t size);
extern void*    prg_mem_copy_create (const void* src, size_t size);

/* Pooled memory objects. prg_pmo_define takes (name, element size, capacity) and hands back the
 * kernel's own Pmohandle -- ip/ip_addr_v4.ex.c:159-208 declares four `static Pmohandle` and fills
 * them from prg_pmo_define, which is what says the handle type is shared with op_prg_pmo_*.
 * prg_pmo_dealloc takes ONE argument, the pointer: all five reference call sites do. */
extern Pmohandle    prg_pmo_define (const char* name, unsigned size, int capacity);
extern Pmohandle    prg_pmo_define_with_props (const char* name, unsigned size, int capacity, int props);
extern void*        prg_pmo_alloc (Pmohandle handle);
extern void         prg_pmo_dealloc (void* ptr);

/* Chunked memory objects. Unlike the pooled kind the element size is given at the ALLOCATION,
 * not at the definition: prg_cmo_define takes a name alone (ip_addr_v4.ex.c:211) and
 * prg_cmo_alloc takes (handle, size) (ip_addr_v4.ex.c:1849, 3958). */
extern Cmohandle    prg_cmo_define (const char* name);
extern void*        prg_cmo_alloc (Cmohandle handle, size_t size);
extern void         prg_cmo_dealloc (void* ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_MEM_FUNCS_H_INCL_ */
