/* prg_log.h -- the reference's prg log store, RECONSTRUCTED from reference usage.
 * Every call site is in the design and import libraries, which are out of scope here, so nothing
 * is implemented behind these: each aborts naming itself. See prg_types.h for provenance.
 * Ours, not copied. */

#ifndef NETLAB_PRG_LOG_H_INCL_
#define NETLAB_PRG_LOG_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct PrgT_Log_Store*  PrgT_Log_Store_Handle;

/* kernel_include/prg_log.h:84-94, all eight and in its order. Debug was missing here until
 * 2026-12-22, which put every other severity one below the reference's (finding K57). */
typedef enum PrgT_Log_Severity_Type {
    PrgC_Log_Severity_Debug = 0,
    PrgC_Log_Severity_Information,
    PrgC_Log_Severity_Notice,
    PrgC_Log_Severity_Warning,
    PrgC_Log_Severity_Error,
    PrgC_Log_Severity_Critical,
    PrgC_Log_Severity_Alert,
    PrgC_Log_Severity_Emergency
} PrgT_Log_Severity_Type;

typedef enum PrgT_Log_Value_Type {
    PrgC_Log_Value_Type_String = 0,
    PrgC_Log_Value_Type_Integer = 1,
    PrgC_Log_Value_Type_Severity = 2
} PrgT_Log_Value_Type;

typedef enum PrgT_Log_Store_Status {
    PrgC_Log_Store_Success = 0,
    PrgC_Log_Store_Failure = 1
} PrgT_Log_Store_Status;

#define PrgC_Log_Store_Read                     1
#define PrgC_Log_Col_Name_Severity              "Severity"
#define PRGC_LOG_OPEN_OPT_WRITE                 0x1
#define PRGC_LOG_OPEN_OPT_HIDE_DATE             0x2
#define PRGC_LOG_OPEN_OPT_INCLUDE_SEVERITY      0x4
#define PRGC_LOG_WRITE_OPT_COLUMN_NAME          0x1
#define PRGC_LOG_ENTRY_WRITE_IGNORE_LIMIT       0x2
#define PRGC_LOG_SIZE_NO_LIMIT                  (-1)

extern PrgT_Log_Store_Handle    prg_log_open (const char* name, const char* subname, int options,
                                              PrgT_Log_Store_Status* status_ptr);
extern PrgT_Log_Store_Handle    prg_log_store_tfile_open (const char* name, const char* subname,
                                                          int tfile_type, int options,
                                                          PrgT_Log_Store_Status* status_ptr);
extern void                     prg_log_store_close (PrgT_Log_Store_Handle handle);
extern PrgT_Compcode            prg_log_column_add (PrgT_Log_Store_Handle handle, const char* column_name,
                                                    PrgT_Log_Value_Type value_type, int options);
extern PrgT_Compcode            prg_log_column_child_dependency_add (PrgT_Log_Store_Handle handle,
                                                                     const char* parent, const char* child);
extern void                     prg_log_max_log_rows_set (PrgT_Log_Store_Handle handle, int max_rows);
extern PrgT_Compcode            prg_log_tfile_assoc (PrgT_Log_Store_Handle handle, int tfile_type,
                                                     const char* file_name);
/* Variadic: the four reference sites pass 12, 21 and 24 arguments -- a handle, an option mask and
 * then column-name/value pairs. */
extern PrgT_Compcode            prg_log_write (PrgT_Log_Store_Handle handle, int options, ...);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_LOG_H_INCL_ */
