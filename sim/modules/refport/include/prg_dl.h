/* prg_dl.h -- the reference's prg dynamic-loader wrapper, RECONSTRUCTED from reference usage.
 * See prg_types.h for provenance. Nothing is implemented behind these: this product loads no
 * shared objects at run time and each procedure aborts naming itself. Ours, not copied.
 *
 * The include guard is the reference's OWN name, not one of ours. include/server_config.h:32
 * writes `#ifndef PRG_DL_H` / `#include "prg_dl.h"`, which both names the guard and shows that a
 * reference header is allowed to see it -- so getting it wrong would include this file twice.
 * The same line above it gives prg.h's guard as HDR_PRG_H. */

#ifndef PRG_DL_H
#define PRG_DL_H

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct PrgT_Dl_Shobj {
    void*   handle;
    char*   name;
} PrgT_Dl_Shobj;

extern PrgT_Compcode    prg_dl_shobj_load (const char* name, PrgT_Dl_Shobj* shobj_ptr);
extern void*            prg_dl_sym_get (PrgT_Dl_Shobj* shobj_ptr, const char* symbol_name);

#if defined(__cplusplus)
}
#endif

#endif /* PRG_DL_H */
