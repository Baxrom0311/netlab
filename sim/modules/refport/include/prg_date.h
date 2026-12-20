/* prg_date.h -- the reference's prg calendar date, RECONSTRUCTED from reference usage.
 * See prg_types.h for the provenance of this whole family. Ours, not copied. */

#ifndef NETLAB_PRG_DATE_H_INCL_
#define NETLAB_PRG_DATE_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* A SCALAR, and that is forced rather than chosen: PRGC_DATE_VALUE_UNDEFINED is passed as a date
 * ARGUMENT BY VALUE at utilities/oms/oms_basetraf.ex.c and oms_bgutil.ex.c
 * (`prg_profile_volume_get (hndl, PRGC_DATE_VALUE_UNDEFINED, PRGC_DATE_VALUE_UNDEFINED, ...)`),
 * and no reference site reads a member of one. Seconds, like every other time this library
 * exchanges with the kernel. */
typedef double          PrgT_Date;

#define PRGC_DATE_VALUE_UNDEFINED                       (-1e100)
#define PRGC_DATE_OPT_USE_TIMEZONE_PREF                 0x1
#define PRGC_DATE_OPT_INCLUDE_TIMEZONE_STR_USE_PREF     0x2
#define PrgC_Date_String_Format_Standard                0

extern PrgT_Compcode    prg_date_current_get (PrgT_Date* date_ptr);
extern PrgT_Compcode    prg_date_offset_get (PrgT_Date base, PrgT_Date date, double* offset_ptr);
extern PrgT_Compcode    prg_date_offset_add (PrgT_Date base, double offset, PrgT_Date* date_ptr);
extern PrgT_Compcode    prg_date_to_string_convert (PrgT_Date date, int format, int options,
                                                    char* out_str, int out_size);
extern PrgT_Compcode    prg_date_from_string_convert (const char* date_str, int format, int options,
                                                      PrgT_Date* date_ptr);
extern PrgT_Compcode    prg_date_from_standard_convert (const char* date_str, PrgT_Date* date_ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_DATE_H_INCL_ */
