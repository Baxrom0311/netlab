/* prg.h -- the reference's prg (program support) library, umbrella header, RECONSTRUCTED.
 *
 * PROVENANCE: ours. Nothing here is copied from OPNET Modeler; see prg_types.h for how the whole
 * family was derived from reference usage, and for why there is a prg_types.h at all.
 *
 * The include guard is the reference's OWN name, HDR_PRG_H, not one of ours:
 * include/server_config.h:28 writes `#ifndef HDR_PRG_H` / `#include "prg.h"`, so a reference
 * header both knows the name and relies on it.
 *
 * It pulls in the WHOLE library, and that is measured rather than chosen. The first cut of this
 * header covered only the list, memory, string, hash and vector headers, on the argument that a
 * file using the graph or the mapping includes that header by name. Re-measuring the corpus
 * against it produced 1516 "unknown type name 'PrgT_Profile_Handle'" and 403 for
 * 'PrgT_Mapping_Handle' -- from include/oms_basetraf_ext.h and include/ams_atm_interfaces_v3.h,
 * neither of which includes a profile or mapping header anywhere in its closure. So the umbrella
 * is the whole library, and the same measurement settled something larger about opnet.h; see the
 * note at its own `#include <prg.h>`.
 */

#ifndef HDR_PRG_H
#define HDR_PRG_H

/* The prg library's export marker, as kernel_include/prg.h:18-22 defines it: DLLEXPORT inside the
 * library, DLLIMPORT for its clients, and both are empty here (include/opnet.h). Taken from the
 * reference, 2026-12-31: ref/include/prg_color.h, copied verbatim, declares its procedures with it.
 * The two markers are defined here too, identically, for a file that reaches prg.h before opnet.h. */
#ifndef DLLEXPORT
#  define DLLEXPORT
#endif
#ifndef DLLIMPORT
#  define DLLIMPORT
#endif
#if defined (PRG_LIB_INTERNAL) || defined (OPD_SIM_INTERNAL)
#  define PRG_IMPORT	DLLEXPORT
#else
#  define PRG_IMPORT	DLLIMPORT
#endif

#include <prg_types.h>
#include <prg_mem_funcs.h>
#include <prg_list_funcs.h>
#include <prg_string_funcs.h>
#include <prg_string_hash_funcs.h>
#include <prg_bin_hash.h>
#include <prg_vector.h>
#include <prg_mapping.h>
#include <prg_ip_address.h>
#include <prg_date.h>
#include <prg_profile.h>
#include <prg_graph.h>
#include <prg_graph_alg.h>
#include <prg_djk.h>
#include <prg_log.h>
#include <prg_env.h>
#include <prg_dl.h>
#include <prg_file_funcs.h>
#include <prg_fl_ext.h>
#include <prg_geo.h>

/* Multi-threading. Both procedures take the address of a PrgT_Mt_Spinlock; the only reference
 * client is ip/ip_cmn_rte_table.ex.c, which brackets its table updates with the pair. */
#if defined(__cplusplus)
extern "C" {
#endif
extern void     prg_mt_spinlock_acquire (PrgT_Mt_Spinlock* lock_ptr);
extern void     prg_mt_spinlock_release (PrgT_Mt_Spinlock* lock_ptr);
#if defined(__cplusplus)
}
#endif

#endif /* HDR_PRG_H */
