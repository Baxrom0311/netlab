/* prg_fl_ext.h -- the reference's prg licence-feature query, RECONSTRUCTED from reference usage.
 * Two call sites, both in the design library. Nothing is implemented behind it: this product has
 * no licence manager and the procedure aborts naming itself. See prg_types.h for provenance.
 * Ours, not copied. */

#ifndef NETLAB_PRG_FL_EXT_H_INCL_
#define NETLAB_PRG_FL_EXT_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

extern PrgT_Compcode    prg_fl_permit_status_get (const char* feature_name, int* status_ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_FL_EXT_H_INCL_ */
