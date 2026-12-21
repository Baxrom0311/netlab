/* prg_env.h -- the reference's prg environment attributes, RECONSTRUCTED from reference usage.
 * See prg_types.h for provenance. Nothing is implemented behind these: this product has no
 * preference database and each procedure aborts naming itself. Ours, not copied. */

#ifndef NETLAB_PRG_ENV_H_INCL_
#define NETLAB_PRG_ENV_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

typedef enum PrgT_Env_Attr_Type {
    PrgC_Env_Attr_String = 0,
    PrgC_Env_Attr_Boolean = 1,
    PrgC_Env_Attr_List = 2
} PrgT_Env_Attr_Type;

#define PRGC_PREFERENCE_OPT_NONE    0x0

extern PrgT_Compcode    prg_env_attr_value_get (PrgT_Env_Attr_Type type, const char* attr_name,
                                                void* value_ptr);
/* All four of these were reconstructed wrongly and are corrected from the reference's own
 * kernel_include/prg_env.h:25-48, which is the authority: prg_env_release_get WRITES into a
 * caller's buffer and returns nothing (:44-45), prg_env_db_write returns nothing (:47-48), and
 * both preference procedures take the attribute TYPE first and a description string fourth, where
 * ours had the group first and no description at all (:25-28, :33-37). No caller in this product
 * reaches any of them, so nothing changes behaviour -- which is the point: nm -u cannot see a wrong
 * argument order, and a stub that links is not a stub that is right. */
extern void             prg_env_release_get (char* buffer);
extern void             prg_env_db_write (void);
extern PrgT_Compcode    prg_preference_value_get (PrgT_Env_Attr_Type attr_type,
                                                  const char* group_name, const char* attr_name,
                                                  const char* description_string, int options,
                                                  void* value_ptr);
extern PrgT_Compcode    prg_preference_value_set (PrgT_Env_Attr_Type attr_type,
                                                  const char* group_name, const char* attr_name,
                                                  const char* description_string, int options,
                                                  void* value_ptr);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_ENV_H_INCL_ */
