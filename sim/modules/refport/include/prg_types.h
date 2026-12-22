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

/* PrgT_List is the reference's VosT_Ll_Desc, so this header needs vos.h. 71 sources reach
 * prg_list_funcs.h without opnet.h, so it cannot be left to opnet.h to have included it. vos.h is
 * C-only here -- see the note on it in opnet.h -- and a C++ translation unit gets the same
 * declarations from opnet.h's own half instead. */
#if !defined(__cplusplus)
#include <vos.h>
#endif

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

/* Failure is 0 and Success is 1, as kernel_include/prg.h:48-52 has them:
 *     typedef enum PrgT_Compcode { PrgC_Compcode_Failure = 0, PrgC_Compcode_Success = 1 } ...
 * They were 0 for Success and 1 for Failure here until 2026-12-22. The comment that stood here
 * said those were "the kernel's own numeric values" and that "no reference site reads a prg
 * completion code as a number"; neither had been checked and the first was false (finding K55).
 * The reference's two families agree on FAILURE (0, as OPC_COMPCODE_FAILURE) and NOT on success
 * (1 here, -1 for OPC_COMPCODE_SUCCESS), and its sources mix them: ip/ip_addr_v4.ex.c's
 * inet_address_subnet_next is declared Compcode and returns a PrgT_Compcode. A caller that asks
 * "did it fail" is right with either; one that compares with the other family's SUCCESS is the
 * reference's own mismatch and behaves here as it does there. */
#define PrgC_Compcode_Failure   0
#define PrgC_Compcode_Success   1

/* `Prg_Compcode` and `Prg_List` are the reference's own older spellings and are still on the
 * declarations in include/dm_lsr_ers.h and include/ip_dgram_sup.h, the second of which is a model
 * header. They are the same types. */
typedef PrgT_Compcode   Prg_Compcode;

#define PRGC_NIL                ((void*) 0)
#define PRGC_TRUE               1
#define PRGC_FALSE              0

/* ------------------------------------------------------------------------------------------
 * PRG_ARG_UNUSED wraps a PARAMETER NAME inside a declaration -- `int PRG_ARG_UNUSED (in_intf)`
 * in ip_firewall.ex.c:4115, in both the prototype and the definition. prg.h:28 forwards it to
 * VOS_ARG_UNUSED, which vos.h:1103-1109 defines as nothing in C++ and as a RENAME to
 * unused_arg_<name> in C. The rename is the point and not a detail: ip/ip_dispatch.pr.c:12631
 * wraps a parameter called `code` and then declares a local `int code` at :12641, which only
 * compiles because the parameter has been renamed away. Expanding to the bare name, as the
 * reconstruction here did, makes that a redeclaration.
 *
 * The unused attribute is ours and is kept: the parameter then really is unused, and without it
 * every one of the 1115 occurrences would be an error under this project's bar.
 * ---------------------------------------------------------------------------------------- */
#if defined(__cplusplus)
#define PRG_ARG_UNUSED(_name)
#elif defined(__GNUC__)
#define PRG_ARG_UNUSED(_name)   unused_arg_ ## _name __attribute__ ((unused))
#else
#define PRG_ARG_UNUSED(_name)   unused_arg_ ## _name
#endif

/* Allocation flag taken by prg_pmo_define_with_props. */
#define PRGC_MEM_DONT_CLEAR     0x1

/* ------------------------------------------------------------------------------------------
 * List. The layout is REAL and not opaque, because reference model structs embed PrgT_List BY
 * VALUE: with an incomplete type 361 of the 555 sources fail with "field has incomplete type".
 * It is no longer ours. The reference's own prg_list_funcs.h:20 and prg.h:36 say the list IS the
 * virtual OS's, and vos.h:1352-1366 gives it six members where the reconstruction here had three
 * -- 40 bytes against 24, in a struct models embed in a state block. The reconstruction also made
 * PrgT_List_Cell a type of its own, where the reference has model code hold cells as VosT_Ll_Cell*
 * directly, which is what nine sources failed on.
 * ---------------------------------------------------------------------------------------- */
/* In C++ <vos.h> is not included -- vos.h:1771 declares operator new with a dynamic exception
 * specification, removed in C++17, behind a guard that cannot be switched off -- so the two names
 * are declared here INCOMPLETE and nothing more. That is deliberate rather than a shortfall: no
 * C++ translation unit may embed either by value, because the layout then would be ours and could
 * silently drift from the reference's. A C++ caller holds them only through a pointer, which is
 * all the reference's own declarations need (ip_addr_v4.h takes PrgT_List*). Anything in C++ that
 * needs the layout goes through the C shim, where <vos.h> is the single authority. */
#if defined(__cplusplus)
typedef struct VosT_Ll_Cell VosT_Ll_Cell;
typedef struct VosT_Ll_Desc VosT_Ll_Desc;
#endif

typedef VosT_Ll_Cell    PrgT_List_Cell;
typedef VosT_Ll_Desc    PrgT_List;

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
/* prg.h:61 -- the map callback takes the walk state first and the element second. */
typedef int             (*PrgT_List_Map_Proc) (void* state, void* element);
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
/* The same typedef the reference's own osys_random.h:35,73 makes. Repeated rather than included
 * because osys_random.h includes prg.h, which includes this header. */
typedef struct OsysT_Random_Stream_Handle   OsysT_Random_Stream_Handle;
typedef OsysT_Random_Stream_Handle          PrgT_Random_Gen;

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_TYPES_H_INCL_ */
