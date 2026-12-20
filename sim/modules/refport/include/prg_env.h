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
extern const char*      prg_env_release_get (int which);
extern PrgT_Compcode    prg_env_db_write (void);
extern PrgT_Compcode    prg_preference_value_get (const char* group, const char* name, int type,
                                                  void* value_ptr, int size, int options);
extern PrgT_Compcode    prg_preference_value_set (const char* group, const char* name, int type,
                                                  const void* value_ptr, int size, int options);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_ENV_H_INCL_ */
