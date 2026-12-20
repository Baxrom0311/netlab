/* prg_profile.h -- the reference's prg traffic-profile store, RECONSTRUCTED from reference usage.
 * See prg_types.h for provenance. Nothing is implemented behind these: the profiles live in the
 * reference's project files, which this product does not read, and each procedure aborts naming
 * itself. Ours, not copied. */

#ifndef NETLAB_PRG_PROFILE_H_INCL_
#define NETLAB_PRG_PROFILE_H_INCL_

#include <prg_types.h>
#include <prg_date.h>

#if defined(__cplusplus)
extern "C" {
#endif

#define PRGC_PROFILE_SPEC_MAX_LENGTH    512
typedef char            PrgT_Profile_Spec [PRGC_PROFILE_SPEC_MAX_LENGTH];
typedef struct PplT_Profile*        PrgT_Profile_Handle;

/* The data entry is a point, and both members are named by the reference's own callers:
 * utilities/oms/oms_basetraf.ex.c indexes `bps_values [i].x` and `.y` throughout, x against dates
 * and y against a rate, so both are doubles. */
typedef struct PrgT_Profile_Data_Entry {
    double  x;
    double  y;
} PrgT_Profile_Data_Entry;

#define PRGC_NIL_PROFILE_HANDLE                     ((PrgT_Profile_Handle) 0)
#define PRGC_PROFILE_DATA_VALUE_UNDEFINED           (-1e100)
#define PRGC_PROFILE_DATA_OPT_INCLUDE_INITIAL       0x1
#define PRGC_PROFILE_DATA_OPT_INCLUDE_UNDEFINED     0x2
#define PRGC_PROFILE_MERGE_OPT_START_TIME_FORCED    0x1
#define PrgC_Profile_Merge_Add                      0

/* prg_profile_funcs.h:42 -- the array parameter decays, so this is a const char*. */
extern PrgT_Profile_Handle      prg_profile_load (const PrgT_Profile_Spec spec);
extern void                     prg_profile_unload (PrgT_Profile_Handle handle);
extern PrgT_Date                prg_profile_start_time_get (PrgT_Profile_Handle handle);
extern double                   prg_profile_volume_get (PrgT_Profile_Handle handle, PrgT_Date from,
                                                        PrgT_Date to, int options);
extern PrgT_Profile_Data_Entry* prg_profile_all_data_entries_get_bt (PrgT_Profile_Handle handle,
                                                                     PrgT_Date base_time, int options,
                                                                     int* num_entries_ptr);
extern PrgT_Compcode            prg_profile_avg_and_max_get (PrgT_Profile_Handle handle,
                                                             double* avg_ptr, double* max_ptr);
extern PrgT_Profile_Handle      prg_profiles_merge_bt (PrgT_Profile_Handle a, PrgT_Profile_Handle b,
                                                       int merge_kind, int options);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_PROFILE_H_INCL_ */
