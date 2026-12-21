/* oma_ot_shim.c -- the five Oma_Ot_* procedures ref/src/oms_ot_support.ex.c reaches.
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
 * that caller, and these are exactly the five procedures its text names. The other sixteen stay
 * undeclared and unlinked.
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
