/* prg_file_funcs.h -- the reference's prg file and typed-file procedures, RECONSTRUCTED from
 * reference usage. See prg_types.h for provenance. This product reads no model-file tree, so
 * nothing is implemented behind these and each aborts naming itself. Ours, not copied. */

#ifndef NETLAB_PRG_FILE_FUNCS_H_INCL_
#define NETLAB_PRG_FILE_FUNCS_H_INCL_

#include <prg_types.h>
#include <prg_list_funcs.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* The typed-file kinds the reference asks for by name. */
typedef enum PrgT_Tfile_Type {
    PrgC_Tfile_Type_Network = 4,
    PrgC_Tfile_Type_Gdf = 24,
    PrgC_Tfile_Type_Outtables = 126,
    PrgC_Tfile_Type_Cml = 55,
    PrgC_Tfile_Type_XML = 155,
    PrgC_Tfile_Type_Pdf_Sim = 18
} PrgT_Tfile_Type;

#define PRGC_PATH_SEPARATOR_CHAR    '/'
#define PrgC_Path_Name_Is_Dir       1

extern PrgT_Compcode    prg_file_path_create (const char* path, int options);
extern PrgT_Compcode    prg_file_delete (const char* path, int options);
extern PrgT_Compcode    prg_file_temp_pathname_get (const char* prefix, char** path_ptr);
extern PrgT_Compcode    prg_file_typed_file_prepare_write (const char* name, PrgT_Tfile_Type type,
                                                           char** path_ptr);
extern PrgT_Boolean     prg_path_name_is_dir (const char* path);
extern PrgT_Compcode    prg_tfile_path_get (const char* file_name, PrgT_Tfile_Type type,
                                            char* path_out, int path_size);
extern PrgT_List*       prg_tfile_name_list_get (PrgT_Tfile_Type type);
extern PrgT_List*       prg_dir_contents (const char* path);
extern PrgT_List*       prg_gdf_read (const char* file_name);

#if defined(__cplusplus)
}
#endif

#endif /* NETLAB_PRG_FILE_FUNCS_H_INCL_ */
