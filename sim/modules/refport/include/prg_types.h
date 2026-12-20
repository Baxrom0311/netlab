/* prg_types.h -- the base types, constants and macros of the reference's `prg` (program support)
 * library, RECONSTRUCTED.
 *
 * PROVENANCE. This file is NOT copied from OPNET Modeler. The extracted installation at
 * ~/opnet_std/std/ ships 525 model headers but not one `prg_*.h`, so every reference source that
 * uses the library does so against files that are absent. The declarations here were DERIVED FROM
 * REFERENCE USAGE across the 555 sources and 525 headers of that installation: the names, the
 * arities, the argument order and the by-value-or-by-pointer question are the reference's; the
 * text, and every struct layout, are ours.
 *
 * Why this header exists under a name the reference does not use. `ip_addr_v4.h` includes only
 * `prg_ip_address.h` and `prg_bin_hash.h`, yet uses `PrgT_Boolean`, `PrgT_Compcode` and
 * `PrgT_List`; `prg_list_funcs.h` is included by 71 files that never include `prg.h`. So the
 * library HAS a base header that each of its public headers pulls in -- but no reference file
 * includes it directly, so its name is not observable. This is it, under a name of ours. Every
 * other prg_*.h here includes it.
 *
 * This header is a C surface. It must stay compilable by a C compiler: no C++ in it.
 */

#ifndef NETLAB_PRG_TYPES_H_INCL_
#define NETLAB_PRG_TYPES_H_INCL_

#include <stddef.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* ------------------------------------------------------------------------------------------
 * Scalars.
 *
 * PrgT_Boolean is `typedef int`, not an enum or a char: it is assigned OPC_TRUE/OPC_FALSE as
 * often as PRGC_TRUE/PRGC_FALSE, returned from procedures that also return 0 and 1, and compared
 * with int expressions. Measured, it is the single largest missing type in the corpus: 9613 of
 * roughly 21 000 missing-type diagnostics before this header existed.
 * ---------------------------------------------------------------------------------------- */
typedef int             PrgT_Boolean;
typedef int             PrgT_Compcode;

/* The two completion codes are given the kernel's own numeric values. No reference site reads a
 * prg completion code as a number, so the values are not observable from usage -- but three model
 * sources (ip_firewall.ex.c, ospf/cspf_support.ex.c, utilities/oms/oms_tan.ex.c) use OPC_COMPCODE_*
 * and PrgC_Compcode_* in the same file, and keeping the pairs equal is what makes it impossible
 * for the two spellings to disagree in such a file. */
#define PrgC_Compcode_Success   0
#define PrgC_Compcode_Failure   1

/* `Prg_Compcode` and `Prg_List` are the reference's own older spellings and are still on the
 * declarations in include/dm_lsr_ers.h and include/ip_dgram_sup.h, the second of which is a model
 * header. They are the same types. */
typedef PrgT_Compcode   Prg_Compcode;

#define PRGC_NIL                ((void*) 0)
#define PRGC_TRUE               1
#define PRGC_FALSE              0

/* ------------------------------------------------------------------------------------------
 * PRG_ARG_UNUSED wraps a PARAMETER NAME inside a declaration -- `int PRG_ARG_UNUSED (in_intf)`
 * in ip_firewall.ex.c:4115, in both the prototype and the definition -- so it must expand to the
 * name. The unused attribute is added because the parameter then really is unused and this
 * project builds reference C under -Wall -Wextra -Werror with no per-file relaxation; without it
 * every one of the 1115 occurrences would be an error.
 * ---------------------------------------------------------------------------------------- */
#if defined(__GNUC__)
#define PRG_ARG_UNUSED(_name)   _name __attribute__ ((unused))
#else
#define PRG_ARG_UNUSED(_name)   _name
#endif

/* Allocation flag taken by prg_pmo_define_with_props. */
#define PRGC_MEM_DONT_CLEAR     0x1

/* ------------------------------------------------------------------------------------------
 * List. The layout is REAL and not opaque, because reference model structs embed PrgT_List BY
 * VALUE: with an incomplete type 361 of the 555 sources fail with "field has incomplete type".
 * The members are ours; nothing in the corpus reads them, every access goes through the
 * procedures in prg_list_funcs.h, so the only constraint usage imposes is that an all-zero
 * PrgT_List is a valid empty list -- which it is, and which matters because models embed one in
 * a state block the kernel zeroes and then use it without calling prg_list_init.
 * ---------------------------------------------------------------------------------------- */
typedef struct PrgT_List_Cell {
    struct PrgT_List_Cell*  next;
    struct PrgT_List_Cell*  prev;
    void*                   data;
} PrgT_List_Cell;

typedef struct PrgT_List {
    PrgT_List_Cell*         head;
    PrgT_List_Cell*         tail;
    int                     size;
} PrgT_List;

typedef PrgT_List       Prg_List;

/* List positions. The reference spells these both ways and model code mixes them freely --
 * `prg_list_insert (lptr, e, OPC_LISTPOS_TAIL)` occurs beside the PRGC_ spelling -- so the two
 * pairs have to be the same values. */
#define PRGC_LISTPOS_HEAD       (-1)
#define PRGC_LISTPOS_TAIL       (-2)

/* Callback shapes. The `*`-or-not distinction below is the reference's, read off its casts:
 * `(PrgT_List_Dealloc_Proc*) melc_path_info_destroy` casts to a POINTER to the named type, so
 * that name is a function type; `(PrgT_Hash_Cell_Dealloc_Proc) prg_string_free` does not, so that
 * one is already a pointer type. */
typedef void            PrgT_List_Dealloc_Proc (void* elem_ptr);
typedef int             (*PrgT_List_Compare_Proc) (const void* a_ptr, const void* b_ptr);
typedef int             (*PrgT_List_Equal_Proc) (const void* a_ptr, const void* b_ptr);
typedef void            (*PrgT_Hash_Cell_Dealloc_Proc) (void* elem_ptr);

/* ------------------------------------------------------------------------------------------
 * Multi-threading spinlock. It is a SCALAR, not a struct, and that is forced by usage rather
 * than chosen: PRGC_MT_SPINLOCK_INIT appears both as a static initialiser
 * (utilities/oms/nato.ex.c:75, tpal/tpal_api.ex.c:427) and on the right of a plain assignment
 * (ip/ip_cmn_rte_table.ex.c:463). A braced initialiser cannot do the second and a compound
 * literal cannot do the first, so no aggregate spelling satisfies both.
 *
 * The reference's own prg_mt.h:55 spells it `volatile int`, and this is a DELIBERATE deviation
 * rather than an oversight. It is volatile there because the reference's acquire spins on a plain
 * load (Vos_Spinlock_Acquire, vos.h:536); ours is a real atomic read-modify-write over
 * std::atomic_ref (src/prg_c_shim.cpp), and std::atomic_ref<volatile int> has no
 * compare_exchange_weak -- measured 2026-12-20, rejected by GCC 15 and Clang 21 alike. volatile
 * would therefore cost the atomicity and buy nothing an acquire/release pair does not already
 * guarantee. The two spellings have the same layout and the same static initialiser, so no
 * reference source can tell them apart.
 * ---------------------------------------------------------------------------------------- */
typedef int             PrgT_Mt_Spinlock;
#define PRGC_MT_SPINLOCK_INIT   0

typedef struct PrgT_Mutex       PrgT_Mutex;
/* PrgT_Random_Gen is typedef'd by the reference's own osys_random.h, under ref/include/. */

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_TYPES_H_INCL_ */
