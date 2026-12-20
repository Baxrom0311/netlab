/* prg_string_funcs.h -- the reference's prg string procedures, RECONSTRUCTED from reference usage.
 * See prg_types.h for the provenance of this whole family. Ours, not copied. */

#ifndef NETLAB_PRG_STRING_FUNCS_H_INCL_
#define NETLAB_PRG_STRING_FUNCS_H_INCL_

#include <prg_types.h>
#include <opnet.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* Allocation. prg_string_copy returns a heap copy (213 model sites) and prg_string_free releases
 * one; `prg_list_insert (lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL)` followed later by
 * `prg_list_clear (lptr, prg_mem_free)` is what says the two allocators are the same heap.
 * prg_string_const interns a string that is never freed (18 sites, all keys handed to a hash
 * table that outlives the caller's buffer). */
extern char*            prg_string_copy (const char* string);
extern void             prg_string_free (char* string);
extern const char*      prg_string_const (const char* string);

/* Comparison. Both return strcmp's sign convention: `prg_list_sort (lptr,
 * (PrgT_List_Compare_Proc) strcmp)` occurs beside `(PrgT_List_Equal_Proc)
 * prg_string_order_case_insensitive`, so the two are interchangeable in that position. */
extern int              prg_string_order (const char* a, const char* b);
extern int              prg_string_order_case_insensitive (const char* a, const char* b);

/* Conversion. Both take the destination by pointer and report success separately. */
extern PrgT_Compcode    prg_string_to_integer (const char* string, int* value_ptr);
extern PrgT_Compcode    prg_string_to_double (const char* string, double* value_ptr);

/* Decomposition: splits on a delimiter set and returns a list of heap strings, each freeable with
 * prg_mem_free, like the kernel's op_prg_str_decomp. A second argument of 0 means white space. */
extern PrgT_List*       prg_str_decomp (const char* string, const char* delimiters);

/* Formatting. Five arguments: value, field width, number of decimals, destination buffer, and an
 * option mask of the PRGC_STRING_FROM_* flags below. */
#define PRGC_STRING_FROM_DOUBLE_NONE                    0x0
#define PRGC_STRING_FROM_DOUBLE_PAD_LEAD_SPACES         0x1
#define PRGC_STRING_FROM_DOUBLE_PAD_TRAIL_ZEROS         0x2
#define PRGC_STRING_FROM_DOUBLE_REMOVE_TRAIL_ZEROS      0x4
#define PRGC_STRING_FROM_DOUBLE_NO_THOUSAND_SEPARATOR   0x8
#define PRGC_STRING_FROM_INT_PAD_LEAD_SPACES            0x1

extern PrgT_Compcode    prg_string_double_format (double value, int width, int decimals,
                                                  char* out_string, int options);
extern PrgT_Compcode    prg_string_int64_format (OpT_Int64 value, int width, int decimals,
                                                 char* out_string, int options);

/* Format state: a reusable thousands/decimal-separator context. Design-library only. */
typedef struct PrgT_Format_State    PrgT_Format_State;
extern PrgT_Format_State*   prg_string_format_state_create (void);
extern void                 prg_string_format_state_destroy (PrgT_Format_State* state_ptr);
extern PrgT_Compcode        prg_string_format_state_update (PrgT_Format_State* state_ptr, int options);
extern PrgT_Compcode        prg_string_format_state_format (PrgT_Format_State* state_ptr, double value,
                                                            int width, int decimals, char* out_string);

/* Locale. prg_string_posix_locale_begin returns the locale it displaced and
 * prg_string_posix_locale_end restores it (utilities/oms/oms_string_support.ex.c brackets its
 * strtod calls with the pair). */
extern char*            prg_string_locale_get (int category);
extern void             prg_string_locale_begin (const char* locale);
extern void             prg_string_locale_end (const char* locale);
extern char*            prg_string_posix_locale_begin (void);
extern void             prg_string_posix_locale_end (char* saved_locale);
extern char             prg_string_decimal_point_char_get (void);
extern char             prg_string_list_separator_char_get (void);
extern PrgT_Compcode    prg_string_double_unlocalize (char* string);

/* Regular expressions. Five arguments: subject, pattern, options, and two out parameters for the
 * matched range, both passed as OPC_NIL at all six reference sites. */
#define PRGC_STR_REGEXP_OPT_IGNORE_CASE     0x1
extern PrgT_Boolean     prg_string_regexp_match (const char* string, const char* pattern, int options,
                                                 int* start_ptr, int* length_ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_STRING_FUNCS_H_INCL_ */
