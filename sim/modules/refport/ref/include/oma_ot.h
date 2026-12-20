/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\oma_ot.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/oma_ot.h (34258 bytes). Not our work. Used under the permission recorded
 * in sim/CONTRACT.md. The only change is this header.
 *
 * The Output Table (report) API. Reached by 511 of the 555 reference sources, because the
 * reference's own prg_log.h includes it.
 */
/* oma_ot.h */

/****************************************/
/*  	 Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_OMA_OT_H
#define HDR_OMA_OT_H

#ifndef HDR_OMA_EXPORT_H
#  include "oma_export.h"
#endif

#ifndef HDR_PRG_H
#  include "prg.h"
#endif

#if defined (__cplusplus)
extern "C" {
#endif

/****** Constants *******/
extern const char OmaC_Ot_Default_Report_Name [];
extern const char OmaC_Ot_Global_Object_Path [];

#define OMAC_OT_DBL_INFINITY            1.0E100
#define OMAC_OT_INT_INFINITY            0x7FFFFFFF
#define OMAC_OT_INT64_INFINITY          VOSC_NA_INT64_INFINITY

#define OMAC_OT_INT_UNDEF               (OMAC_OT_INT_INFINITY - 1)
#define OMAC_OT_INT64_UNDEF             (OMAC_OT_INT64_INFINITY - 1)
#define OMAC_OT_DBL_UNDEF               (2 * OMAC_OT_DBL_INFINITY)
#define OMAC_OT_STR_UNDEF               " "

/* Options for Oma_Ot_Writer_Open_With_Options. */
#define OMAC_OT_WRITER_OPEN_OPT_CREATE					(0)
#define OMAC_OT_WRITER_OPEN_OPT_APPEND					(1<<0)
#define OMAC_OT_WRITER_OPEN_OPT_FORCE_WRITE_ONCE		(1<<1)
#define OMAC_OT_WRITER_OPEN_OPT_FORCE_WRITE_MANY		(1<<2)

/* Options for Oma_Ot_Template_Column_Add. */
#define OMAC_OT_TABLE_COLUMN_OPT_MULTIPLE_VALUES_PER_CELL	(1<<0)
#define OMAC_OT_TABLE_COLUMN_OPT_INHERIT_PREVIOUS_VALUE		(1<<1)
#define OMAC_OT_TABLE_COLUMN_OPT_PREFORMATTED_TEXT (1<<2)

/* Options for Oma_Ot_Table_Cell_Options_Set. */
#define OMAC_OT_TABLE_CELL_OPT_OBJECT_NAME	(1<<0)

/* Options for Oma_Ot_Writer_Template_Remove. */
#define OMAC_OT_TEMPLATE_REMOVE_OPT_NONE			(0)
#define OMAC_OT_TEMPLATE_REMOVE_OPT_IF_NO_TABLES	(1<<0)
#define OMAC_OT_TEMPLATE_REMOVE_OPT_REMOVE_TABLES	(1<<1)

/* deprecated name */
#define OMAC_OT_TABLE_TEMPLATE_OPT_MULTIPLE_VALUES_PER_CELL \
		OMAC_OT_TABLE_COLUMN_OPT_MULTIPLE_VALUES_PER_CELL

/*Option values passed to OmaT_Ot_Progress_Proc */
#define OMAC_OT_PROGRESS_FINISH			(-1)
#define OMAC_OT_PROGRESS_ADVANCE		(-2)

/****** Type Definitions *******/

typedef enum
{
    OmaC_Ot_Value_Type_Integer = 0,
    OmaC_Ot_Value_Type_Double,
    OmaC_Ot_Value_Type_String,
    OmaC_Ot_Value_Type_String_Shared,
	OmaC_Ot_Value_Type_Date_Integer,
	OmaC_Ot_Value_Type_Date_Double,
    OmaC_Ot_Value_Type_Int64
} OmaT_Ot_Value_Type;

typedef enum OmaT_Ot_Table_Type
{
	OmaC_Table_Type_unknown = 0,
	OmaC_Table_Type_Global,
	OmaC_Table_Type_Site,
	OmaC_Table_Type_Link,
	OmaC_Table_Type_Path,
	OmaC_Table_Type_Demand
} OmaT_Ot_Table_Type;

typedef enum OmaT_Ot_Hotlink_Valid_Fields
{
  OMAC_HOTLINK_OBJECT_FIELD_SET       = (1<<0),
  OMAC_HOTLINK_ATTRIBUTE_FIELD_SET    = (1<<1),
  OMAC_HOTLINK_TABLE_FIELD_SET        = (1<<2)
} OmaT_Ot_Hotlink_Valid_Fields;

typedef struct OmaT_Ot_Writer          OmaT_Ot_Writer;
typedef struct OmaT_Ot_Reader          OmaT_Ot_Reader;
typedef struct OmaT_Ot_Table           OmaT_Ot_Table;
typedef struct OmaT_Ot_Template        OmaT_Ot_Template;
typedef struct OmaT_Ot_Hot_Link        OmaT_Ot_Hot_Link;
typedef struct OmaT_Ot_Report_Specs    OmaT_Ot_Report_Specs;
typedef struct OmaT_Ot_Reader_Iterator OmaT_Ot_Reader_Iterator;
typedef struct OmaT_Ot_Writer_Iterator OmaT_Ot_Writer_Iterator;

typedef int (*OmaT_Ot_Progress_Proc) (int count_or_option);

typedef int (*OmaT_Ot_Table_Sort_Proc) (OmaT_Ot_Table *ot_table_ptr,
	const void *sort_data_ptr, int row_a, int row_b);

/*****************************/
/*    OT WRITER FUNCTIONS    */
/*****************************/

/* Create the OT writer.                                                   */
/* ot_file_name_or_path specifies the desired name or path of the OT file  */
/* NOTE: The writer should be freed using Oma_Ot_Writer_Close              */
OMA_DLLEXPORT OmaT_Ot_Writer *
Oma_Ot_Writer_Open (const char *ot_file_name_or_path);

/* Create or reopen an OT file for writing based on the supplied options. */
/* NOTE: The writer should be freed using Oma_Ot_Writer_Close             */
OMA_DLLEXPORT OmaT_Ot_Writer *
Oma_Ot_Writer_Open_With_Options (const char *ot_file_name_or_path,
	int open_options);

/* Write OT data to file and destroy the writer.                           */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Writer_Close (OmaT_Ot_Writer *ot_writer_ptr);

/* Write current OT data to file */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Writer_Flush (OmaT_Ot_Writer *ot_writer_ptr);

/* Create a table template.                                                       */
/* The table template is used to specify the core properties of the table columns */
/* NOTE: We do not provide the functionality to destroy a table template.         */
/* All the templates will be destroyed when the OT writer is destroyed.           */
OMA_DLLEXPORT OmaT_Ot_Template *
Oma_Ot_Writer_Template_Add (OmaT_Ot_Writer *ot_writer_ptr);

/* Find a template associated with the writer by matching the template name. */
OMA_DLLEXPORT OmaT_Ot_Template *
Oma_Ot_Writer_Template_Find (OmaT_Ot_Writer *ot_writer_ptr,
	const char *template_name);

/* Remove a template associated with the writer and, optionally, any tables */
/* associated with the template. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Writer_Template_Remove (OmaT_Ot_Writer *ot_writer_ptr,
	OmaT_Ot_Template *template_ptr, int template_remove_options);

/* Removes all templates associated with the writer that are not currently */
/* referenced by any tables that have been written so far. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Writer_Unused_Templates_Remove (OmaT_Ot_Writer *ot_writer_ptr);

/* Create table for specified object, using specified template.            */
/*                                                                         */
/* : category_and_table_name specifies the key descriptors for the table.  */
/*    It should be of the form "ATM.Interface Configuration", where "ATM"  */
/*    is the category and "Interface Configuration" is the table name.     */
/*  NOTE: both category and table name fields are required                 */
/* : report_name specifies the report this belongs to. Set it to           */
/*    PRGC_NIL if not required.                                            */
/* : obj_path specifies the hierarchical object path. Set it to PRGC_NIL for */
/*    global tables.                                                       */
/*                                                                         */
/* NOTE: The returned table is owned by the writer and will be destroyed   */
/* when the writer is closed.  Explicitly destroying the table with 	   */
/* Oma_Ot_Table_Destroy before the writer is closed will safely free the   */
/* data structure, but the table will still be included in the output file.*/
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Writer_Table_Add (OmaT_Ot_Writer *ot_writer_ptr,
    OmaT_Ot_Table_Type type, const char *report_name, const char *obj_path,
	const char *category_and_table_name, OmaT_Ot_Template *template_ptr);

/* Removes the specified table from the OT file. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Writer_Table_Remove (OmaT_Ot_Writer *ot_writer_ptr,
    const char *report_name, const char *obj_path,
	const char *category_and_table_name);

/* Finds an existing table within the OT file. */
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Writer_Table_Find (OmaT_Ot_Writer *ot_writer_ptr,
    const char *report_name, const char *obj_path,
	const char *category_and_table_name);

/* Associate the OT file with a network model.                             */
/*                                                                         */
/* model_name specifies the network model.  Should be of the form          */
/*     <project>-<scenario>.                                               */
OMA_DLLEXPORT void
Oma_Ot_Writer_Network_Model_Name_Set (OmaT_Ot_Writer* ot_writer_ptr,
	const char* model_name);

/* Returns the name of network model associated with the OT file.          */
OMA_DLLEXPORT const char*
Oma_Ot_Writer_Network_Model_Name_Get (OmaT_Ot_Writer* ot_writer_ptr);

/* Create iterator for list of tables matching following criteria:         */
/*  : category_and_table_name: the key table descriptors                   */
/*  : obj_path: hierarchical object path                                   */
/*  : report_name: the table's grouping, if any                             */
/* Any of the above values can be set to PRGC_NIL if all tables of that    */
/* type are required.                                                      */
/* NOTE: The returned iterator should be freed using                       */
/*       Oma_Ot_Writer_Iterator_Destroy                                    */
OMA_DLLEXPORT OmaT_Ot_Writer_Iterator *
Oma_Ot_Writer_Iterator_Create (OmaT_Ot_Writer *ot_writer_ptr,
	const char *report_name, const char *obj_path,
	const char *category_and_table_name);

/* Advance iterator to next table                                          */
/* Returns PRGC_TRUE if next table matching current criteria does exist,   */
/* and returns PRGC_FALSE if no more matching tables are found.            */
OMA_DLLEXPORT int
Oma_Ot_Writer_Iterator_Forward (OmaT_Ot_Writer_Iterator *iterator_ptr);

/* Get the current table from the iterator.                                */
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Writer_Iterator_Table_Get (OmaT_Ot_Writer_Iterator *iterator_ptr);

/* Get the report name of the current table in the iterator                */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Writer_Iterator_Report_Name_Get (OmaT_Ot_Writer_Iterator *iterator_ptr,
	char *report_name_buffer, int buffer_len);

/* Get the object path of the current table in the iterator                */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Writer_Iterator_Object_Path_Get (OmaT_Ot_Writer_Iterator *iterator_ptr,
	char *object_path_buffer, int buffer_len);

/* Get the table name of the current table in the iterator                 */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Writer_Iterator_Table_Name_Get (OmaT_Ot_Writer_Iterator *iterator_ptr,
	char *category_and_table_name_buffer, int buffer_len);

/* Destroy the iterator after use.                                         */
OMA_DLLEXPORT void
Oma_Ot_Writer_Iterator_Destroy (OmaT_Ot_Writer_Iterator *iterator_ptr);


/*****************************/
/*    OT READER FUNCTIONS    */
/*****************************/

/* Open OT file for reading.                                               */
/* The reader should be closed using Oma_Ot_Reader_Close, to free its data */
OMA_DLLEXPORT OmaT_Ot_Reader *
Oma_Ot_Reader_Open (const char *ot_file_name_or_path);

/* Close OT file after reading.                                            */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Reader_Close (OmaT_Ot_Reader *ot_reader_ptr);

/* Attach to OT file before reading data.                                  */
/* NOTE: Call Oma_Ot_Reader_Detach when done reading.                      */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Reader_Attach (OmaT_Ot_Reader *ot_reader_ptr);

/* Detach from OT file to indicate end of reading.                         */
/* NOTE: The OT file will be closed when the attach count is 0.            */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Reader_Detach (OmaT_Ot_Reader *ot_reader_ptr);

/* Get the table specified by:                                             */
/*  : 'report_name' is the table's grouping, if any                         */
/*  : 'obj_path' is the hierarchical object path                           */
/*  : 'category_and_table_name' contains the key table descriptors         */
/* NOTE: The returned table should be freed using Oma_Ot_Table_Destroy     */
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Reader_Table_Get (OmaT_Ot_Reader *ot_reader_ptr,
    const char *report_name, const char *obj_path,
    const char *category_and_table_name);

/* Check if specified table exists:                                        */
/*  : 'report_name' is the table's grouping, if any                         */
/*  : 'obj_path' is the hierarchical object path                           */
/*  : 'category_and_table_name' contains the key table descriptors         */
OMA_DLLEXPORT int
Oma_Ot_Reader_Table_Exists (OmaT_Ot_Reader *ot_reader_ptr,
    const char *report_name, const char *obj_path,
    const char *category_and_table_name);

/* Like Oma_Ot_Reader_Table_Get except that not all of the cell data is    */
/* read from disk.  In particular, this can be significantly faster if you */
/* only want to access, say, the template and row count attributes.        */
/* NOTE: The returned table should be freed using Oma_Ot_Table_Destroy     */
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Reader_Table_Partial_Get (OmaT_Ot_Reader *ot_reader_ptr,
    const char *report_name, const char *obj_path,
    const char *category_and_table_name, int first_row, int partial_row_count);

/* Create iterator for list of tables matching following criteria:         */
/*  : category_and_table_name: the key table descriptors                   */
/*  : obj_path: hierarchical object path                                   */
/*  : report_name: the table's grouping, if any                             */
/* Any of the above values can be set to PRGC_NIL if all tables of that    */
/* type are required.                                                      */
/* NOTE: The returned iterator should be freed using                       */
/*       Oma_Ot_Reader_Iterator_Destroy                                    */
OMA_DLLEXPORT OmaT_Ot_Reader_Iterator *
Oma_Ot_Reader_Iterator_Create (OmaT_Ot_Reader *ot_reader_ptr,
     const char *report_name, const char *obj_path,
     const char *category_and_table_name);

/* Get the current table from the iterator.                                */
/* NOTE: The returned table should be freed using Oma_Ot_Table_Destroy     */
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Reader_Iterator_Table_Get (OmaT_Ot_Reader_Iterator *iter);

/* Like Oma_Ot_Reader_Iterator_Table_Get except that not all of the cell   */
/* data is read from disk.  In particular, this can be significantly	   */
/* faster if you only want to access, say, the template and row count 	   */
/* attributes.                                                             */
/* NOTE: The returned table should be freed using Oma_Ot_Table_Destroy     */
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Reader_Iterator_Table_Partial_Get (OmaT_Ot_Reader_Iterator *iter,
	int first_row, int partial_row_count);

/* Advance iterator to next table                                          */
/* Returns PRGC_TRUE if next table matching current criteria does exist,   */
/* and returns PRGC_FALSE if no more matching tables are found.            */
OMA_DLLEXPORT int
Oma_Ot_Reader_Iterator_Forward (OmaT_Ot_Reader_Iterator *iter);

/* Get the report name of the current table in the iterator                */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Reader_Iterator_Report_Name_Get (OmaT_Ot_Reader_Iterator *iter,
     char *report_name_buffer, int buffer_len);

/* Get the object path of the current table in the iterator                */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Reader_Iterator_Object_Path_Get (OmaT_Ot_Reader_Iterator *iter,
     char *object_path_buffer, int buffer_len);

/* Get the table name of the current table in the iterator                 */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Reader_Iterator_Table_Name_Get (OmaT_Ot_Reader_Iterator *iter,
     char *category_and_table_name_buffer, int buffer_len);

/* Get the hidden status of the current table in the iterator			   */
OMA_DLLEXPORT PrgT_Boolean
Oma_Ot_Reader_Iterator_Table_Is_Hidden (OmaT_Ot_Reader_Iterator *iter);

/* Destroy the iterator after use.                                         */
OMA_DLLEXPORT void
Oma_Ot_Reader_Iterator_Destroy (OmaT_Ot_Reader_Iterator *iter);

/* To specify a custom progress proc when reading tables from an OT file */
OMA_DLLEXPORT void
Oma_Ot_Progress_Proc_Set (OmaT_Ot_Progress_Proc progress_proc);

OMA_DLLEXPORT OmaT_Ot_Progress_Proc
Oma_Ot_Progress_Proc_Get (void);

/**********************************/
/*    TABLE TEMPLATE FUNCTIONS    */
/**********************************/

/* Get the name of the specified template. */
OMA_DLLEXPORT const char *
Oma_Ot_Template_Name_Get (OmaT_Ot_Template *template_ptr);

/* Set the name of the specified template. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Template_Name_Set (OmaT_Ot_Template *template_ptr,
	const char *template_name);

/* Add new column to specified template.                                   */
/*  : column_tag is the unique ID for this column                          */
/*  : format_string can be NIL or be something like "%.12g" or "0x%lX".    */
/*  : If (options & OMAC_OT_TABLE_COLUMN_OPT_MULTIPLE_VALUES_PER_CELL),  */
/*  then collects to the same column are put together into a dynamically   */
/*  grown array. Otherwise, collects to the same column between row writes */
/*  causes the former value to be overwritten by the latter value.         */
/*  Currently, this is the only option supported.                          */
/*                                                                         */
OMA_DLLEXPORT int /* returns index of new column */
Oma_Ot_Template_Column_Add (OmaT_Ot_Template *template_ptr,
    const char *column_tag, const char *column_title,
    const char *format_string, OmaT_Ot_Value_Type value_type,
    int options);

/* Get the number of columns in the specified template                     */
OMA_DLLEXPORT int
Oma_Ot_Template_Column_Count_Get (OmaT_Ot_Template *template_ptr);

/* Get the index of a particular column tag. */
OMA_DLLEXPORT int
Oma_Ot_Template_Column_Index_Get (OmaT_Ot_Template *template_ptr,
	const char *column_tag);

/* Get the column title for the specified column                           */
OMA_DLLEXPORT const char *
Oma_Ot_Template_Column_Title_Get (
    OmaT_Ot_Template *template_ptr, int column_index);

/* Set the column title for the specified column. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Template_Column_Title_Set (
    OmaT_Ot_Template *template_ptr, int column_index, const char *title);

/* Get the format string for the specified column                          */
OMA_DLLEXPORT const char *
Oma_Ot_Template_Column_Format_String_Get (
    OmaT_Ot_Template *template_ptr, int column_index);

/* Set the format string for the specified column. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Template_Column_Format_String_Set (
    OmaT_Ot_Template *template_ptr, int column_index,
	const char *format_string);

/* Get the column tag for the specified column                             */
OMA_DLLEXPORT const char *
Oma_Ot_Template_Column_Tag_Get (
    OmaT_Ot_Template *template_ptr, int column_index);

/* Get the value type of the specified column                              */
OMA_DLLEXPORT OmaT_Ot_Value_Type
Oma_Ot_Template_Column_Value_Type_Get (
    OmaT_Ot_Template *template_ptr, int column_index);

/* Get the options value for the specified column                          */
OMA_DLLEXPORT int
Oma_Ot_Template_Column_Options_Get (
    OmaT_Ot_Template *template_ptr, int column_index);

/* Set the options value for the specified column. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Template_Column_Options_Set (
    OmaT_Ot_Template *template_ptr, int column_index, int column_options);

/*******************************/
/*    TABLE WRITE FUNCTIONS    */
/*******************************/

/* Set value of table cell specified by: current row, column_tag           */
/*  The type of the variable argument is determined by the type specified  */
/*  in the template                                                        */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Value_Set (OmaT_Ot_Table *ot_table_ptr,
	const char *column_tag, .../* int, double, const char * */);

/* Set value of table cell specified by: current row, column_index	       */
/*  The type of the variable argument is determined by the type specified  */
/*  in the template                                                        */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Nth_Cell_Value_Set (OmaT_Ot_Table *ot_table_ptr,
	int column_index, .../* int, double, const char * */);

/* Set the options value of table cell specified by: current row, column_tag */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Options_Set (OmaT_Ot_Table *ot_table_ptr,
	const char *column_tag, int options);

/* Set the options value of table cell specified by: current row, 			*/
/*  column_index															*/
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Nth_Cell_Options_Set (OmaT_Ot_Table *ot_table_ptr,
	int column_index, int options);

/* Set the hotlink value of table cell specified by: current row, column_tag */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Hot_Link_Set (OmaT_Ot_Table *ot_table_ptr,
	const char *column_tag, OmaT_Ot_Hot_Link *hot_link_ptr);

/* Set the hotlink value of table cell specified by: current row,			*/
/*  column_index */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Nth_Cell_Hot_Link_Set (OmaT_Ot_Table *ot_table_ptr,
	int column_index, OmaT_Ot_Hot_Link *hot_link_ptr);

/* Set array of values of table cell specified by: current row, column_tag */
/*  The type of the variable argument is determined by the type specified  */
/*  in the template                                                        */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Value_Array_Set (OmaT_Ot_Table *ot_table_ptr,
    const char *column_tag, int num_of_values,
    ... /* int[], double[], or const char *[] */);

/* Set array of values of table cell specified by: current row, column_index */
/*  The type of the variable argument is determined by the type specified  */
/*  in the template                                                        */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Nth_Cell_Value_Array_Set (OmaT_Ot_Table *ot_table_ptr,
    int column_index, int num_of_values,
    ... /* int[], double[], or const char *[] */);

/* Set the array of hotlink values of table cell specified by: current row, column_tag */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Hot_Link_Array_Set (OmaT_Ot_Table *ot_table_ptr,
	const char *column_tag, int num_of_values,
	OmaT_Ot_Hot_Link **hot_link_ptr);

/* Set the array of hotlink values of table cell specified by: current row, */
/*  column index */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Nth_Cell_Hot_Link_Array_Set (OmaT_Ot_Table *ot_table_ptr,
	int column_index, int num_of_values, OmaT_Ot_Hot_Link **hot_link_ptr);

/* Write current row to writer and discard current column values           */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Row_Write (OmaT_Ot_Table *ot_table_ptr);

/* Write current row to writer, and retain current column values           */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Row_Write_And_Keep (OmaT_Ot_Table *ot_table_ptr);

/* Cancel writing of current row                                           */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Row_Clear (OmaT_Ot_Table *ot_table_ptr);

/* Indicate that all the rows for the specified table have been written    */
/* This results in the freeing of temporary table storage memory           */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Write_Complete (OmaT_Ot_Table *ot_table_ptr);

/* Set the row value into which the next Row_Write will insert data. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Collect_Row_Index_Set (OmaT_Ot_Table *ot_table_ptr, int to_row);

/* Get the row value into which the next Row_Write will insert data. */
OMA_DLLEXPORT int
Oma_Ot_Table_Collect_Row_Index_Get (OmaT_Ot_Table *ot_table_ptr);

/* Remove the specified rows of written data. */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Rows_Remove (OmaT_Ot_Table *ot_table_ptr, int first_row,
	int row_count);

/* Sort the rows of the table based on the specified sort proc.            */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Rows_Sort (OmaT_Ot_Table *ot_table_ptr,
	OmaT_Ot_Table_Sort_Proc sort_proc, const void *sort_data_ptr);

/* Simple sort proc that sorts the row of the tables based on the values   */
/* in a single column, whose index should be cast to (const void *) and    */
/* passed in the sort_data_ptr argument.                                   */
OMA_DLLEXPORT int
Oma_Ot_Table_By_Column_Sort_Proc (OmaT_Ot_Table *ot_table_ptr,
	const void *sort_data_ptr, int row_a, int row_b);

/* Set the table's caption                                                 */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Caption_Set (OmaT_Ot_Table *ot_table_ptr,
     const char *table_caption);

/* Set the table's footer                                                  */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Footer_Set (OmaT_Ot_Table *ot_table_ptr,
     const char *table_footer);

/* Set the Base name of the Report Spec file associated with this		*/
/* table (only necessary if the name differs from the table name).		*/
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Report_Spec_Name_Set (OmaT_Ot_Table *ot_table_ptr,
	const char * report_spec_name);

/* Set the table's hidden status                                           */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Hidden_Set (OmaT_Ot_Table *ot_table_ptr,
     int hidden);

/* Destroy table                                                           */
OMA_DLLEXPORT void
Oma_Ot_Table_Destroy (OmaT_Ot_Table *ot_table_ptr);

/* Clone the table. */
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Table_Copy (OmaT_Ot_Table *ot_table_ptr);

/* Clone part of the table. */
OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Table_Partial_Copy (OmaT_Ot_Table *ot_table_ptr, int first_row,
	int partial_row_count, PrgT_Boolean stub_missing_rows);

/************************/
/*  HOTLINK FUNCTIONS   */
/************************/

/* Create new hotlink object                                               */
/* NOTE: Destroy the hotlink using Oma_Ot_Hot_Link_Destroy after use       */
OMA_DLLEXPORT OmaT_Ot_Hot_Link *
Oma_Ot_Hot_Link_Create (void);

/* Destroy hotlink                                                         */
OMA_DLLEXPORT void
Oma_Ot_Hot_Link_Destroy (OmaT_Ot_Hot_Link *hot_link_ptr);

/* Set the object field of the hotlink                                     */
/*  This is the hierarchical object path of the linked object              */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Hot_Link_Object_Set (OmaT_Ot_Hot_Link *hot_link_ptr,
	const char *obj_path);

/* Set the attribute field of the hotlink                                  */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Hot_Link_Attribute_Set (OmaT_Ot_Hot_Link *hot_link_ptr,
	const char *attr_path);

/* Set the table field of the hotlink                                      */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Hot_Link_Table_Set (OmaT_Ot_Hot_Link *hot_link_ptr,
	const char *category_and_table_name);

/* Get the fields which are set in the specified hotlink                   */
OMA_DLLEXPORT OmaT_Ot_Hotlink_Valid_Fields
Oma_Ot_Hot_Link_Valid_Fields_Get (OmaT_Ot_Hot_Link *hot_link_ptr);

/* Get the object field of the hotlink                                     */
OMA_DLLEXPORT const char *
Oma_Ot_Hot_Link_Object_Get (OmaT_Ot_Hot_Link *hot_link_ptr);

/* Get the attribute field of the hotlink                                  */
OMA_DLLEXPORT const char *
Oma_Ot_Hot_Link_Attribute_Get (OmaT_Ot_Hot_Link *hot_link_ptr);

/* Get the table field of the hotlink                                      */
OMA_DLLEXPORT const char *
Oma_Ot_Hot_Link_Table_Get (OmaT_Ot_Hot_Link *hot_link_ptr);

/*******************************/
/*    TABLE QUERY FUNCTIONS    */
/*******************************/

/* Get the name of the category and table as category.table_name		*/
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Category_And_Name_Get (OmaT_Ot_Table* table_ptr, char* name_buf,
	int* buf_len_ptr);

/* Get the number of rows in the specified table                           */
OMA_DLLEXPORT int
Oma_Ot_Table_Row_Count_Get (OmaT_Ot_Table *ot_table_ptr);

/* Get the template used by a table                                        */
OMA_DLLEXPORT OmaT_Ot_Template *
Oma_Ot_Table_Template_Get (OmaT_Ot_Table *ot_table_ptr);

/*  Get value for specified cell in the table                              */
/*  The type of the variable argument is determined by the type specified  */
/*  in the template                                                        */
/*  If the variable argumment type is char *, the string's memory is       */
/*  allocated by this function, and should be freed using prg_mem_free.    */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Value_Get (OmaT_Ot_Table *ot_table_ptr, int row,
	int column, void *value_reference /* int *, double *, char ** */);

/* Get hotlink value for specified cell                                    */
OMA_DLLEXPORT OmaT_Ot_Hot_Link *
Oma_Ot_Table_Cell_Hot_Link_Get (OmaT_Ot_Table *ot_table_ptr, int row,
      int column);

/* Get options value for specified cell                                    */
OMA_DLLEXPORT int
Oma_Ot_Table_Cell_Options_Get (OmaT_Ot_Table *ot_table_ptr, int row,
    int column);

/* Get count of values in specified cell                                   */
OMA_DLLEXPORT int
Oma_Ot_Table_Cell_Value_Count_Get (OmaT_Ot_Table *ot_table_ptr, int row,
     int column);

/* Get array of values in specified cell                                   */
/*  The type of the variable argument is determined by the type specified  */
/*  in the template                                                        */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Value_Array_Get (OmaT_Ot_Table *ot_table_ptr, int row,
	int column, void *value_array /* int [], double [], char *[] */);

/* Get indexed value for specified cell in the table                       */
/*  The type of the variable argument is determined by the type specified  */
/*  in the template                                                        */
/*  If the variable argumment type is char *, the string's memory is       */
/*  allocated by this function, and should be freed using prg_mem_free.    */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Nth_Value_Get (OmaT_Ot_Table *ot_table_ptr, int row,
	int column, int value_index,
	void *value_reference /* int *, double *, char ** */);

/* Get count of hotlinks in specified cell                                 */
OMA_DLLEXPORT int
Oma_Ot_Table_Cell_Hot_Link_Count_Get (OmaT_Ot_Table *ot_table_ptr, int row,
     int column);

/* Get array of hotlinks in specified cell                                 */
/*  : 'hotlink_array' should be an array of 'array_count' OmaT_Ot_Hot_Link */
/*     pointers                                                            */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Cell_Hot_Link_Array_Get (OmaT_Ot_Table *ot_table_ptr, int row,
	int column, int array_count, OmaT_Ot_Hot_Link **hotlink_array);

/* Get string length of caption of specified table                         */
OMA_DLLEXPORT int
Oma_Ot_Table_Caption_Length_Get (OmaT_Ot_Table *ot_table_ptr);

/* Get caption of specified table                                          */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Caption_Get (OmaT_Ot_Table *ot_table_ptr,
     char *table_caption_buffer, int buffer_len);

/* Get string length of footer of specified table                          */
OMA_DLLEXPORT int
Oma_Ot_Table_Footer_Length_Get (OmaT_Ot_Table *ot_table_ptr);

/* Get footer of specified table                                           */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Footer_Get (OmaT_Ot_Table *ot_table_ptr,
     char *table_footer_buffer, int buffer_len);

OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Report_Spec_Name_Get (OmaT_Ot_Table *ot_table_ptr,
     char *report_spec_name_buffer, int buffer_len);

/* Get hidden status of specified table                                          */
OMA_DLLEXPORT int
Oma_Ot_Table_Hidden_Get (OmaT_Ot_Table *ot_table_ptr);

/* Export the specified table as XML to the specified file path.				*/
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Table_Xml_Export (OmaT_Ot_Table *ot_table_ptr,
	const char *output_file_name);

/* Get information on partial tables */
/* Set first_row_ptr and partial_row_count_ptr to PRGC_NIL if not interested in */
/* that data */
OMA_DLLEXPORT PrgT_Boolean
Oma_Ot_Table_Is_Partial (OmaT_Ot_Table *ot_table_ptr, int *first_row_ptr, 
	int *partial_row_count_ptr);

/***********************************/
/*    REPORT SPECS FUNCTIONS       */
/***********************************/

/* Open the report specs file, and initialize                                    */
/* The specs file is assumed to be located in the mod_dirs                       */
/* NOTE: Destroy the returned object using Oma_Ot_Report_Specs_Reader_Destroy    */
OMA_DLLEXPORT OmaT_Ot_Report_Specs *
Oma_Ot_Report_Specs_Reader_Create (char *report_name);

/* Destroy report specs object                                                   */
OMA_DLLEXPORT void
Oma_Ot_Report_Specs_Reader_Destroy (OmaT_Ot_Report_Specs *report_specs);

/* Get the string value for a column property.                                   */
/*  : 'buffer_len' specifies the size of property_value                          */
/*  : 'property_value' contains the returned value                               */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Report_Specs_Column_Property_Get (OmaT_Ot_Report_Specs *report_specs,
	const char *column_tag, const char *property_name, char *property_value,
	int buffer_len);

/* Get the string value for a report property.                                   */
/*  : 'buffer_len' specifies the size of property_value                          */
/*  : 'property_value' contains the returned value                               */
OMA_DLLEXPORT PrgT_Compcode
Oma_Ot_Report_Specs_Report_Property_Get (OmaT_Ot_Report_Specs *report_specs,
	const char *property_name, char *property_value, int buffer_len);


/*** Deprecated Names ****/

OMA_DLLEXPORT OmaT_Ot_Template *
Oma_Ot_Writer_Template_Create (OmaT_Ot_Writer *ot_writer_ptr);

OMA_DLLEXPORT OmaT_Ot_Table *
Oma_Ot_Writer_Table_Create (OmaT_Ot_Writer *ot_writer_ptr,
    OmaT_Ot_Table_Type type, const char *report_name, const char *obj_path,
	const char *category_and_table_name, OmaT_Ot_Template *template_ptr);

OMA_DLLEXPORT int
Oma_Ot_Template_Columns_Count_Get (OmaT_Ot_Template *template_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif
