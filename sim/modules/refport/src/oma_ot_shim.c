/* oma_ot_shim.c -- the Oma_Ot_* procedures the reference files compiled into this product reach:
 * five from ref/src/oms_ot_support.ex.c, since 2026-12-22 eight more from
 * ref/src/oms_bgutil.ex.c, then those of later callers, each named below; since 2026-12-23 seven of
 * the reader, from ref/src/ip_ot_support.ex.c.
 *
 * PROVENANCE: ours. The signatures come from ref/include/oma_ot.h, which is the reference's own
 * and is included here rather than restated; no reference code is in this file.
 *
 * The Oma_Ot_* family is the output-table writer: 21 procedures that build a table of columns and
 * rows and write it to an `.ot` file. The refusal and its reason are recorded in
 * sim/modules/refport/CMakeLists.txt -- OmaT_Ot_Writer, _Reader, _Table, _Template and _Hot_Link
 * are opaque forward declarations (oma_ot.h:105-109), and no description of the `.ot` format
 * exists on this machine, so a writer here would either write nothing, which is a plausible zero,
 * or invent a format, which is worse. That refusal also says each procedure gets a body aborting
 * in its own name when the first of its callers is ported, and not before. oms_ot_support.ex.c is
 * that caller, and the first five below are exactly the five procedures its text names.
 *
 * ref/src/oms_bgutil.ex.c is the second caller (2026-12-22) and names eight more, at 141 call
 * sites between :2689 and :11648: the table, row, cell and hot-link half of the writer. Every one
 * of those sites is handed a table that came from Oma_Ot_Writer_Table_Add on a writer that came
 * from Oms_Ot_File_Get -- so in this product none is reachable without first passing
 * Oma_Ot_Writer_Open, which aborts. They get bodies anyway, each aborting in its own name, because
 * netlab_refport_whole_archive_link requires every object in the library to resolve and a body
 * that returned would be the plausible zero. Later callers are named where their procedures begin,
 * below; the seven reader procedures at the end are ip_ot_support.ex.c's.
 *
 * This is C and not C++ because oma_ot.h includes the reference's own vos.h, which cannot be
 * compiled as C++ at all (vos.h:1779 is a dynamic exception specification). Declaring these five
 * in C++ instead would mean restating OmaT_Ot_Value_Type, an unnamed enum that cannot be forward
 * declared -- a reconstruction standing in for a header we have, which sim/AGENTS.md section 7
 * refuses.
 */

#include "oma_ot.h"

/* Defined once, in src/opnet_c_shim.cpp, over netlab::refport::unimplemented. */
extern void netlab_refport_unimplemented (const char* name);

OmaT_Ot_Writer*
Oma_Ot_Writer_Open (const char* ot_file_name_or_path)
	{
	(void) ot_file_name_or_path;
	netlab_refport_unimplemented ("Oma_Ot_Writer_Open");
	return (OmaT_Ot_Writer*) 0;
	}

PrgT_Compcode
Oma_Ot_Writer_Close (OmaT_Ot_Writer* ot_writer_ptr)
	{
	(void) ot_writer_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Writer_Close");
	return (PrgT_Compcode) 0;
	}

OmaT_Ot_Template*
Oma_Ot_Writer_Template_Add (OmaT_Ot_Writer* ot_writer_ptr)
	{
	(void) ot_writer_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Writer_Template_Add");
	return (OmaT_Ot_Template*) 0;
	}

void
Oma_Ot_Writer_Network_Model_Name_Set (OmaT_Ot_Writer* ot_writer_ptr, const char* model_name)
	{
	(void) ot_writer_ptr;
	(void) model_name;
	netlab_refport_unimplemented ("Oma_Ot_Writer_Network_Model_Name_Set");
	}

int
Oma_Ot_Template_Column_Add (OmaT_Ot_Template* template_ptr, const char* column_tag,
	const char* column_title, const char* format_string, OmaT_Ot_Value_Type value_type,
	int options)
	{
	(void) template_ptr;
	(void) column_tag;
	(void) column_title;
	(void) format_string;
	(void) value_type;
	(void) options;
	netlab_refport_unimplemented ("Oma_Ot_Template_Column_Add");
	return 0;
	}

/* ---- reached by ref/src/oms_bgutil.ex.c -------------------------------------------------------- */

OmaT_Ot_Table*
Oma_Ot_Writer_Table_Add (OmaT_Ot_Writer* ot_writer_ptr, OmaT_Ot_Table_Type type,
	const char* report_name, const char* obj_path, const char* category_and_table_name,
	OmaT_Ot_Template* template_ptr)
	{
	(void) ot_writer_ptr;
	(void) type;
	(void) report_name;
	(void) obj_path;
	(void) category_and_table_name;
	(void) template_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Writer_Table_Add");
	return (OmaT_Ot_Table*) 0;
	}

PrgT_Compcode
Oma_Ot_Table_Cell_Value_Set (OmaT_Ot_Table* ot_table_ptr, const char* column_tag, ...)
	{
	(void) ot_table_ptr;
	(void) column_tag;
	netlab_refport_unimplemented ("Oma_Ot_Table_Cell_Value_Set");
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Oma_Ot_Table_Cell_Hot_Link_Set (OmaT_Ot_Table* ot_table_ptr, const char* column_tag,
	OmaT_Ot_Hot_Link* hot_link_ptr)
	{
	(void) ot_table_ptr;
	(void) column_tag;
	(void) hot_link_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Table_Cell_Hot_Link_Set");
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Oma_Ot_Table_Row_Write (OmaT_Ot_Table* ot_table_ptr)
	{
	(void) ot_table_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Table_Row_Write");
	return (PrgT_Compcode) 0;
	}

OmaT_Ot_Hot_Link*
Oma_Ot_Hot_Link_Create (void)
	{
	netlab_refport_unimplemented ("Oma_Ot_Hot_Link_Create");
	return (OmaT_Ot_Hot_Link*) 0;
	}

void
Oma_Ot_Hot_Link_Destroy (OmaT_Ot_Hot_Link* hot_link_ptr)
	{
	(void) hot_link_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Hot_Link_Destroy");
	}

PrgT_Compcode
Oma_Ot_Hot_Link_Object_Set (OmaT_Ot_Hot_Link* hot_link_ptr, const char* obj_path)
	{
	(void) hot_link_ptr;
	(void) obj_path;
	netlab_refport_unimplemented ("Oma_Ot_Hot_Link_Object_Set");
	return (PrgT_Compcode) 0;
	}

PrgT_Compcode
Oma_Ot_Hot_Link_Table_Set (OmaT_Ot_Hot_Link* hot_link_ptr, const char* category_and_table_name)
	{
	(void) hot_link_ptr;
	(void) category_and_table_name;
	netlab_refport_unimplemented ("Oma_Ot_Hot_Link_Table_Set");
	return (PrgT_Compcode) 0;
	}

/* ref/src/oms_routing_convergence.ex.c is the third caller (2026-12-22) and names one more.
 * Its table comes from Oms_Ot_Table_Create, which passes Oma_Ot_Writer_Open first. */
void
Oma_Ot_Table_Destroy (OmaT_Ot_Table* ot_table_ptr)
	{
	(void) ot_table_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Table_Destroy");
	}

/* ---- reached by ref/src/ip_ot_support.ex.c (2026-12-23) ------------------------------------------
 * The reader half of the writer, named by the routing-table import of ip_ot_support.ex.c
 * (:1900-:1984): it opens an `.ot` file a previous run wrote, finds the routing table in it and
 * reads its cells. The same refusal as above, and for the same reason: no description of the
 * format exists here, so a reader could only invent one. Every one of the seven is reached only
 * after Oma_Ot_Reader_Open, which aborts first, and Oma_Ot_Reader_Open's one caller,
 * ip_cmn_rte_table_import_from_ot (ip_ot_support.ex.c:1839), reaches it only past
 * prg_tfile_path_get at :1875, which this product refuses by name before it (src/prg_c_shim.cpp,
 * NETLAB_NO_ANALOGUE). So none of the seven can run here; they exist so that
 * netlab_refport_whole_archive_link resolves the file. */

OmaT_Ot_Reader*
Oma_Ot_Reader_Open (const char* ot_file_name_or_path)
	{
	(void) ot_file_name_or_path;
	netlab_refport_unimplemented ("Oma_Ot_Reader_Open");
	return (OmaT_Ot_Reader*) 0;
	}

PrgT_Compcode
Oma_Ot_Reader_Close (OmaT_Ot_Reader* ot_reader_ptr)
	{
	(void) ot_reader_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Reader_Close");
	return (PrgT_Compcode) 0;
	}

OmaT_Ot_Table*
Oma_Ot_Reader_Table_Get (OmaT_Ot_Reader* ot_reader_ptr, const char* report_name, const char* obj_path,
	const char* category_and_table_name)
	{
	(void) ot_reader_ptr;
	(void) report_name;
	(void) obj_path;
	(void) category_and_table_name;
	netlab_refport_unimplemented ("Oma_Ot_Reader_Table_Get");
	return (OmaT_Ot_Table*) 0;
	}

PrgT_Compcode
Oma_Ot_Table_Cell_Value_Get (OmaT_Ot_Table* ot_table_ptr, int row, int column, void* value_reference)
	{
	(void) ot_table_ptr;
	(void) row;
	(void) column;
	(void) value_reference;
	netlab_refport_unimplemented ("Oma_Ot_Table_Cell_Value_Get");
	return (PrgT_Compcode) 0;
	}

int
Oma_Ot_Table_Row_Count_Get (OmaT_Ot_Table* ot_table_ptr)
	{
	(void) ot_table_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Table_Row_Count_Get");
	return 0;
	}

OmaT_Ot_Template*
Oma_Ot_Table_Template_Get (OmaT_Ot_Table* ot_table_ptr)
	{
	(void) ot_table_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Table_Template_Get");
	return (OmaT_Ot_Template*) 0;
	}

int
Oma_Ot_Template_Column_Count_Get (OmaT_Ot_Template* template_ptr)
	{
	(void) template_ptr;
	netlab_refport_unimplemented ("Oma_Ot_Template_Column_Count_Get");
	return 0;
	}
