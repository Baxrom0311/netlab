/* prg_env.h -- the reference's prg environment attributes. MIXED PROVENANCE, marked per block:
 * the type and the constants below are the reference's own text, the procedure declarations are
 * ours, reconstructed from reference usage. See prg_types.h for the rest of the provenance.
 * Nothing is implemented behind the procedures: this product has no preference database and each
 * one aborts naming itself. */

#ifndef NETLAB_PRG_ENV_H_INCL_
#define NETLAB_PRG_ENV_H_INCL_

#include <prg_types.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* PROVENANCE: the enumerator list and the five option constants below are copied verbatim from the
 * reference installation, OPNET Modeler 14.5 kernel headers, ~/opnet_std/kernel_include/prg.h
 * lines 434-465 (the brace style and the declaration of the typedef name on its own line are the
 * reference's). Not our work. Used under the permission recorded in sim/CONTRACT.md.
 *
 * They replace a reconstruction that had THREE enumerators in a DIFFERENT ORDER -- String = 0,
 * Boolean = 1, List = 2 -- so every corpus caller that wrote PrgC_Env_Attr_Boolean passed the
 * value the reference reads as PrgC_Env_Attr_List, and every caller that wrote
 * PrgC_Env_Attr_List passed the value it reads as PrgC_Env_Attr_Integer. Nothing observed it,
 * because prg_env_attr_value_get aborts before it looks at the argument; it would have been
 * observed the moment anything stood behind it. The callers in the corpus are
 * utilities/oms/oms_tan.ex.c:258 (List), utilities/oms/oms_basetraf.ex.c:2314 (Boolean),
 * utilities/import/imex_dste/imex_dste_dbox.ex.c:199 (String) and three pipeline stages. */
typedef enum
	{
	PrgC_Env_Attr_String,
	PrgC_Env_Attr_List,
	PrgC_Env_Attr_Integer,
	PrgC_Env_Attr_Double,
	PrgC_Env_Attr_Boolean,		/* either 1 or 0 int */

	/* syaramakala: 3/23/06: SPR 60368: Adding support for */
	/* font and color preferences. */
	PrgC_Env_Attr_Color,
	PrgC_Env_Attr_Font
	} 
PrgT_Env_Attr_Type;

/* constant definitions for prg_preference_value_set()	*/
#define	PRGC_PREFERENCE_OPT_NONE			(0)

/* Preference change will not take effect in this session of the */
/* application, but will be remembered for when the env_db file is */
/* rewritten to disk. */
#define PRGC_PREFERENCE_OPT_NEEDS_RESTART	(1<<1)

/* Write the env_db file after make the specified preference value change. */
#define PRGC_PREFERENCE_OPT_SYNC_ENV_DB		(1<<2)

#define PRGC_PREFERENCE_OPT_FILE			(1<<3)
#define PRGC_PREFERENCE_OPT_DIR				(1<<4)

/* ---- procedures: OURS, reconstructed ---------------------------------------------------------
 *
 * prg_env_attr_value_get's shape below IS the reference's (kernel_include/prg_env.h:21-23). The
 * four that follow it are NOT, and each is a DEVIATION recorded here rather than corrected,
 * because the correction is a two-sided change and the definitions live in src/prg_c_shim.cpp:
 *
 *   prg_env_release_get   reference: void prg_env_release_get (char *buffer)      (prg_env.h:43)
 *                         here:      const char* prg_env_release_get (int)
 *                         The reference FILLS a caller's buffer; three corpus call sites pass one
 *                         (utilities/design/dm_mpls_vpn_gen.ex.c:980 and :1327,
 *                         utilities/import/imex_dste/imex_dste_dbox.ex.c:200). All three are
 *                         unreachable today -- each needs ets_api_model.h or ets_api.h, neither of
 *                         which ships -- so nothing in the corpus observes the mismatch.
 *   prg_env_db_write      reference: void   (prg_env.h:46)     here: PrgT_Compcode
 *   prg_preference_value_get / _set
 *                         reference: (PrgT_Env_Attr_Type, const char *group_name,
 *                                     const char *attr_name, const char *description_string,
 *                                     int options, void *value_ptr)   (prg_env.h:25-36)
 *                         here:      (const char*, const char*, int, void*, int, int)
 *                         Six parameters both ways, in a different order, and the reference's
 *                         FIRST is the attribute type this header's enum names -- so a corpus call
 *                         would bind PrgC_Env_Attr_String to `const char* group`.
 *
 * Three more of the reference's prg_env procedures are declared there and NOT here, because no
 * source in the corpus calls any of them: prg_env_attr_value_set (prg_env.h:31),
 * prg_env_user_name_get (:39) and prg_env_user_home_get (:41). Declaring a procedure that nothing
 * calls buys a link error and no measurement. The preferences-migration API (prg_env.h:52-144,
 * twelve procedures over PrgT_Preference_Transform_Data) is likewise not here and has no corpus
 * caller either.
 */
extern PrgT_Compcode    prg_env_attr_value_get (PrgT_Env_Attr_Type attr_type, const char* attr_name,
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
