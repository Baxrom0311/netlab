/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, utilities/oms/oms_sv.ex.c
 *   size:   43633 bytes, dated 2008-01-21
 *   taken:  2026-12-21
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * The reference's own symbol-to-value package: it parses a port, protocol, DSCP, ToS, precedence
 * or plain number range written either numerically, as `a-b`, or as a symbolic name, and keeps a
 * per-package symbol table. Component 5 of the closure in sim/tools/opnet/README.md; it depends
 * on nothing else in that closure. Eight external procedures.
 */
/****************************************/
/*      Copyright (c) 1986-2008		*/
/*      by OPNET Technologies, Inc.    	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* The following headers are needed to obtain file modification time.	*/
#include <sys/stat.h>

#ifdef HOST_PC_INTEL_WIN32
#include <io.h>

#ifdef __STDC__
#define stat _stat
#endif

#else
#include <unistd.h>
#endif
/* The above headers are needed to obtain file modification time.	*/

#include	<opnet.h>
#include 	<string.h>
#include	<ctype.h>
#include	<stdlib.h>	
#include	<oms_sv.h>
#include	<errno.h>
#include  	<prg.h>
#include	<prg_file_funcs.h>

#define		MAX_VAL(_a,_b) 		(((_a) > (_b))? (_a) : (_b))
#define 	MIN_VAL(_a,_b) 		(((_a) < (_b))? (_a) : (_b))
	
#define 	IPC_PROTOCOL_TCP	6
#define		IPC_PROTOCOL_UDP	17

/* Data types.		*/
/* Data type representing an entry in a hard coded	*/
/* symbol to value translation table.				*/
typedef struct OmsT_Sv_Mapping_Entry
	{
	const char*		symbol;
	OmsT_Sv_Number	value;
	} OmsT_Sv_Mapping_Entry;

/* A mapping from a number range to a symbol.	*/	 
typedef struct OmsT_Sv_Reverse_Mapping_Entry
	{
	OmsT_Sv_Range		range;
	const char*			symbol;
	} OmsT_Sv_Reverse_Mapping_Entry;

/* Different transport protocols.	*/
typedef enum 
	{
	OmsC_Sv_Proto_Udp = 0,
	OmsC_Sv_Proto_Tcp,
	OmsC_Sv_Proto_Number /* Keep last */
	} OmsT_Sv_Protocol;
		

/* Global Varibles	*/
const OmsT_Sv_Range oms_sv_range_invalid = {OMSC_SV_NUMBER_INVALID, OMSC_SV_NUMBER_INVALID};

static PrgT_String_Hash_Table*	hash_table_array [OmsC_Sv_Package_Num_Types];
static OmsT_Sv_Number*			number_array [OmsC_Sv_Package_Num_Types];
static Pmohandle				oms_sv_range_spec_pmh;
static Boolean					oms_sv_range_spec_pmh_init = PRGC_FALSE;
static OmsT_Sv_Reverse_Mapping_Entry**	app_mapping_array [OmsC_Sv_Proto_Number];
static int								num_app_mapping_entries [OmsC_Sv_Proto_Number];		

/* DSCP translation table.	*/
static const OmsT_Sv_Mapping_Entry dscp_symbol_mapping_table [] = {
		{"Best Effort", 0},
		{"Background", 8},
		{"AF11", 10}, {"AF12", 12}, {"AF13", 14}, 
		{"Standard", 16},
		{"AF21", 18}, {"AF22", 20}, {"AF23", 22},
		{"Excellent", 24},
		{"AF31", 26}, {"AF32", 28}, {"AF33", 30},
		{"Streaming Multimedia", 32},
	 	{"AF41", 34}, {"AF42", 36}, {"AF43", 38},
		{"Interactive Multimedia", 40},
		{"EF",   46},  	
		{"Interactive Voice", 48}, 
		{"Reserved", 56}
		};
#define OMSC_SV_DSCP_SYMBOL_MAPPING_TABLE_SIZE	21

/* Redistribution protocol translation table	*/

/** A datatype that represents the		**/
/** set of routing protocols that can 	**/
/** contribute entries to the common  	**/
/** IP route table.						**/
typedef enum
	{
	IpC_Dyn_Rte_Invalid		= -1,
    IpC_Dyn_Rte_Directly_Connected = 0,
	IpC_Dyn_Rte_Ospf		= 1,
	IpC_Dyn_Rte_Rip			= 2,
	IpC_Dyn_Rte_Igrp		= 3,
	IpC_Dyn_Rte_Bgp			= 4,
	IpC_Dyn_Rte_Eigrp		= 5,
	IpC_Dyn_Rte_Isis		= 6,
	IpC_Dyn_Rte_Static		= 7,
    IpC_Dyn_Rte_Ext_Eigrp 	= 8,
	IpC_Dyn_Rte_IBgp		= 9,
	IpC_Dyn_Rte_Default 	= 10,
	IpC_Dyn_Rte_Ripng	 	= 11,
	IpC_Dyn_Rte_Tora	 	= 12,
	IpC_Dyn_Rte_Aodv        = 13,
	IpC_Dyn_Rte_Mobile_IP	= 14,
	IpC_Dyn_Rte_Custom	 	= 15,
	IpC_Dyn_Rte_Number		= 16 /* KEEP LAST */
	} IpT_Rte_Prot_Type;

static const OmsT_Sv_Mapping_Entry redist_proto_symbol_mapping_table [] = {
	{"BGP", IpC_Dyn_Rte_Bgp}, {"direct", IpC_Dyn_Rte_Directly_Connected},
	{"IS-IS", IpC_Dyn_Rte_Isis}, {"local", 0}, {"OSPF", IpC_Dyn_Rte_Ospf},
	{"RIP", IpC_Dyn_Rte_Rip}, {"RIPng", IpC_Dyn_Rte_Ripng}, {"static", IpC_Dyn_Rte_Static},
	{"DVMRP", IpC_Dyn_Rte_Custom}, {"MPLS", IpC_Dyn_Rte_Custom},
	{"PIM dense mode", IpC_Dyn_Rte_Custom}, {"PIM sparse mode", IpC_Dyn_Rte_Custom},
	{"aggregate", IpC_Dyn_Rte_Custom}};

#define OMSC_SV_REDIST_PROTO_SYMBOL_MAPPING_TABLE_SIZE	13

/* Array of gdf file names corresponding to each package	*/
/* For packages that do not use a gdf file (e.g. dscp)		*/
/* the file name will be a null string.						*/
static const char*				oms_sv_gdf_file_names [OmsC_Sv_Package_Num_Types] = {"oms_sv_port_mappings", "oms_sv_protocol_mappings", "", "", ""};

/* Array of min and max values for numbers for each package	*/
static const OmsT_Sv_Number	oms_sv_max_numbers [OmsC_Sv_Package_Num_Types] = {0xffff, 0xff, 0xff, 0xff, 0xff};
static const OmsT_Sv_Number	oms_sv_min_numbers [OmsC_Sv_Package_Num_Types] = {1, -1, 0, 0, 0};

/* Local functions.	*/
static void				oms_sv_package_init_proc (OmsT_Sv_Package_Type package_type);
static void				oms_sv_package_init_from_file (OmsT_Sv_Package_Type package_type);
static void				oms_sv_package_init_from_table (OmsT_Sv_Package_Type package_type, const OmsT_Sv_Mapping_Entry*, int);
static PrgT_Compcode	oms_sv_mapping_file_line_parse (char* line, char** symbol_name_ptr,
							OmsT_Sv_Number* number_ptr, OmsT_Sv_Package_Type package_type);
static int				oms_string_to_int (const char* string, int min_value, int max_value, Boolean* error_ptr);
static void				oms_string_leading_and_trailing_spaces_remove (char* string);

static void		oms_sv_app_num_to_symbol_mapping_parse (void);
static void 	oms_sv_num_to_symbol_mapping_add (PrgT_List* mapping_lptr, Boolean* proto_set_array, const char* line, int min, int max);
static const 
OmsT_Sv_Reverse_Mapping_Entry*			oms_sv_num_to_symbol_mapping_search (OmsT_Sv_Reverse_Mapping_Entry** entry_array, OpT_Int32 number,
											int low_bound, int high_bound);
/* static void								oms_sv_app_num_to_symbol_mapping_print (void);*/
static void								oms_string_to_upper (const char* orig_str, char* copy_str);

/* Callbacks.		*/
EXTERN_C_BEGIN
static int				oms_sv_reverse_mapping_compare (const void* a_ptr, const void* b_ptr);
EXTERN_C_END

/* Call oms_sv_package_init_proc if				*/
/* initialization is not yet complete.				*/
#define oms_sv_package_init(_type)		if (PRGC_NIL == hash_table_array [_type]) oms_sv_package_init_proc (_type);

static void
oms_sv_package_init_proc (OmsT_Sv_Package_Type package_type)
	{
	/** Initialize the OMS Sv package.				**/
	/** 1. Parse the oms_port_mapping.gdf file and	**/
	/**    populate the port_name_htable_ptr table	**/

	FIN (oms_sv_package_init_proc (package_type));

	/* Initialize pool memory object handle.		*/
	if (! oms_sv_range_spec_pmh_init)
		{
		oms_sv_range_spec_pmh = prg_pmo_define ("Oms Sv Specification",
			sizeof (OmsT_Sv_Range_Spec), 64);
		oms_sv_range_spec_pmh_init = PRGC_TRUE;
		}

	/* Some packages use a gdf file. Others use a	*/
	/* hard coded translation table.				*/
	switch (package_type)
		{
		case OmsC_Sv_Package_Type_Port:
		case OmsC_Sv_Package_Type_Protocol:
			/* These packages use a gdf file.		*/
			oms_sv_package_init_from_file (package_type);
			break;

		case OmsC_Sv_Package_Type_Dscp:
			/* The tranlation table is hard coded.	*/
			oms_sv_package_init_from_table (package_type,
				dscp_symbol_mapping_table, OMSC_SV_DSCP_SYMBOL_MAPPING_TABLE_SIZE);
			break;
			
		case OmsC_Sv_Package_Type_Tos:
		case OmsC_Sv_Package_Type_Precedence:
		case OmsC_Sv_Package_Type_Number:
			/* There are no symbolic values in this case	*/
			oms_sv_package_init_from_table (package_type, PRGC_NIL, 0);
			break;

		default:
			/* Invalid package type.				*/
			break;
		}

	/* Return.										*/
	FOUT;
	}

static void
oms_sv_package_init_from_file (OmsT_Sv_Package_Type package_type)
	{
	PrgT_List*			mapping_lptr;
	int					i, num_lines;
	char*				ith_line;
	char*				ith_symbol_name;
	OmsT_Sv_Number		ith_number;
	PrgT_Compcode		status;

	/** Initialize the OMS Sv package.				**/
	/** 1. Parse the oms_port_mapping.gdf file and	**/
	/**    populate the port_name_htable_ptr table	**/

	FIN (oms_sv_package_init_from_file (package_type));

	/* Read the contents of the file.				*/
	mapping_lptr = prg_gdf_read (oms_sv_gdf_file_names [package_type]);

	/* Get the number of lines.						*/
	num_lines = prg_list_size (mapping_lptr);

	/* Handle case where the file is empty.			*/
	if (0 == num_lines)
		{
		/* Create an empty hash table.				*/
		hash_table_array [package_type] = prg_string_hash_table_create (1, 10);

		FOUT;
		}

	/* Create a hash table to hold all the symbols.	*/
	hash_table_array [package_type] = prg_string_hash_table_create (2 * num_lines, 20);

	/* Allocate enough memory for the array to hold	*/
	/* all the numbers.								*/
	number_array [package_type] = (OmsT_Sv_Number*) prg_mem_alloc (num_lines * sizeof (OmsT_Sv_Number));

	/* Loop through each line in the list.			*/
	for (i = 0; i < num_lines; i++)
		{
		/* Get the ith line.						*/
		ith_line = (char*) prg_list_access (mapping_lptr, i);

		/* Call the function that will parse the	*/
		/* line.									*/
		status = oms_sv_mapping_file_line_parse (ith_line, &ith_symbol_name, &ith_number, package_type);

		/* Ignore invalid lines.					*/
		if (PrgC_Compcode_Failure == status)
			{
			continue;
			}

		/* We have a valid line. Store the port		*/
		/* number in the array and store a pointer	*/
		/* to it in the hash table.					*/
		number_array[package_type][i] = ith_number;

		/* Insert the entry into the hash table.	*/
		/* No need to worry about duplicate entries.*/
		/* The second entry will overwrite the first*/
		prg_string_hash_table_item_insert (hash_table_array [package_type],
			ith_symbol_name, number_array[package_type] + i, PRGC_NIL);
		}

	/* Free the memory allocated to the list.		*/
	prg_list_destroy (mapping_lptr, PRGC_TRUE);

	FOUT;
	}

static void
oms_sv_package_init_from_table (OmsT_Sv_Package_Type package_type,
	const OmsT_Sv_Mapping_Entry* mapping_table, int table_size)
	{
	int					i;

	/** Initialize the OMS Sv package.				**/
	/** 1. Parse the oms_port_mapping.gdf file and	**/
	/**    populate the port_name_htable_ptr table	**/

	FIN (oms_sv_package_init_from_table (package_type, mapping_table, table_size));

	/* If the table size is 0, Create an empty hash	*/
	/* table and return.							*/
	if (0 == table_size)
		{
		hash_table_array [package_type] = prg_string_hash_table_create (1, 10);
		
		/* Set the number array to NIL.				*/
		number_array [package_type] = PRGC_NIL;
		FOUT;
		}

	/* Create a hash table to hold all the symbols.	*/
	hash_table_array [package_type] = prg_string_hash_table_create (2 * table_size, 10);

	/* Allocate enough memory for the array to hold	*/
	/* all the numbers.								*/
	number_array [package_type] = (OmsT_Sv_Number*) prg_mem_alloc (table_size * sizeof (OmsT_Sv_Number));

	/* Loop through each line in the list.			*/
	for (i = 0; i < table_size; i++)
		{
		/* We have a valid line. Store the port		*/
		/* number in the array and store a pointer	*/
		/* to it in the hash table.					*/
		number_array[package_type][i] = mapping_table [i].value;

		/* Insert the entry into the hash table.	*/
		/* No need to worry about duplicate entries.*/
		/* The second entry will overwrite the first*/
		prg_string_hash_table_item_insert (hash_table_array [package_type],
			mapping_table [i].symbol, number_array[package_type] + i, PRGC_NIL);
		}

	FOUT;
	}

void*
oms_sv_range_spec_copy (void* range_spec_ptr)
	{
	OmsT_Sv_Range_Spec*	copy_range_spec_ptr;

	/** Allocate memory for a new range specification	**/
	/** structure and copy the contents of the specified**/
	/** structure into it.								**/

	FIN (oms_sv_range_spec_copy (range_spec_ptr));

	/* Allocate enough memory for the new structure.	*/
	copy_range_spec_ptr = (OmsT_Sv_Range_Spec*) prg_pmo_alloc (oms_sv_range_spec_pmh);

	/* Copy the contents of the existing structure into	*/
	/* the new structure.								*/
	*copy_range_spec_ptr = *((OmsT_Sv_Range_Spec*) range_spec_ptr);

	/* Return the new port spec structure.				*/
	FRET (copy_range_spec_ptr);
	}

PrgT_Compcode
oms_sv_range_spec_free (void* range_spec_ptr)
	{
	/** Free the memory allocated to an					**/
	/** OmsT_Sv_Range_Spec structure.					**/

	FIN (oms_sv_range_spec_free (range_spec_ptr));

	prg_mem_free (range_spec_ptr);

	FRET (PrgC_Compcode_Success);
	}

static PrgT_Compcode
oms_sv_mapping_file_line_parse (char* line, char** symbol_name_ptr,
	OmsT_Sv_Number* number_ptr, OmsT_Sv_Package_Type package_type)
	{
	char*	curr_char_ptr;
	char*	number_str;
	Boolean	error;

	/** Parse a line in the Sv mapping gdf file		**/
	/** The expected format is							**/
	/** <symbol name><space(s)><number>[ #<Comment>]	**/

	FIN (oms_sv_mapping_file_line_parse (line, symbol_name_ptr, number_ptr));

	/* Initialize curr_char_ptr to point to before the	*/
	/* first character.									*/
	curr_char_ptr = line - 1;

	/* Ignore any leading whitespace characters.		*/
	while (isspace ((unsigned char) *(++curr_char_ptr)));

	/* curr_char_ptr now points to the start of the		*/
	/* symbol name.										*/
	*symbol_name_ptr = curr_char_ptr;

	/* Decrement the curr_char_ptr so that we perform	*/
	/* the isalnum check for the first character also.	*/
	--curr_char_ptr;

	/* Locate the end of the port name.					*/
	while (! isspace ((unsigned char) *(++curr_char_ptr)))
		{
		/* The port name should consist of only			*/
		/* alphanumerals and '-'s.						*/
		if (! isalnum ((unsigned char) *curr_char_ptr) && ('-' != *curr_char_ptr))
			{
			/* Invalid line. Return failure.			*/
			FRET (PrgC_Compcode_Failure);
			}
		}

	/* curr_char_ptr now points to the first space		*/
	/* character following the symbol name. Replace it	*/
	/* a null character.								*/
	*curr_char_ptr = '\0';

	/* Skip any additional space characters until the	*/
	/* start of the port number.						*/
	while (isspace ((unsigned char) *(++curr_char_ptr)));

	/* curr_char_ptr now points to the start of the		*/
	/* number.											*/
	number_str = curr_char_ptr;

	/* Locate the end of the port number.				*/
	/* Note that negative numbers are allowed.			*/
	while (isdigit ((unsigned char) *curr_char_ptr) || ('-' == *curr_char_ptr))
		{
		++curr_char_ptr;
		}

	/* The character following the number can be one	*/
	/* of three possible values.						*/
	/* 1) null character.								*/
	/* 2) space character(s) separating the port number	*/
	/*    from the comment.								*/
	/* 3) # character signalling the start of a comment	*/
	/* Handle each case appropriately.					*/
	switch (*curr_char_ptr)
		{
		case '\0':
			/* Nothing more to be done.					*/
			break;
		case '#':
			/* Replace the '#' will a null character.	*/
			*curr_char_ptr = '\0';
			break;
		case ' ':
		case '\t':
			/* Replace the space character with a null	*/
			*curr_char_ptr = '\0';

			/* Make sure that the first non-space		*/
			/* character is either a '#' or a null.		*/

			/* Skip space characters.					*/
			while (isspace ((unsigned char) *(++curr_char_ptr)));

			/* Make sure the next character is # or null*/
			if (('#' != *curr_char_ptr) && ('\0' != *curr_char_ptr))
				{
				/* Error. Retrun failure.				*/
				FRET (PrgC_Compcode_Failure);
				}

			/* We have a valid line.					*/
			break;
		default:
			/* Unexpected character. Return failure.	*/
			FRET (PrgC_Compcode_Failure);
		}

	/* port_number_ptr now points to the port number.	*/
	*number_ptr = oms_string_to_int (number_str, oms_sv_min_numbers [package_type],
		oms_sv_max_numbers [package_type], &error);

	/* Return success of failure depening on the value	*/
	/* of the error flag.								*/
	FRET (error ? PrgC_Compcode_Failure : PrgC_Compcode_Success);
	}

static int
oms_string_to_int (const char* string, int min_value, int max_value,
	Boolean* error_ptr)
	{
	int			int_value;
	char*		endptr;

	/** Converts the given string into a integer. If	**/
	/** resulting integer is a value in the range		**/
	/** specified by min_value and max_value, the		**/
	/** integer is returned and error will be set		**/
	/** to false. Even if the value is out of range, it	**/
	/** will be returned, but error will be set to true	**/
	/** If the given string is not a valid integer		**/
	/** representation, 0 will be returned and error	**/
	/** flag will be set to true. Decimal, octal and	**/
	/** hexadecimal representations are supported.		**/

	FIN (oms_string_to_int (string, min_value, max_value, error_ptr));

	/* Reset errno.										*/
	errno = 0;

	/* Call strtol w/ a base of 0.						*/
	int_value = strtol (string, &endptr, 0);

	/* Make sure there were no errors.					*/
	if ((0 == errno) && ('\0' == *endptr))
		{
		/* No errors. Make sure the integer falls within*/
		/* the specified range.							*/
		if ((min_value <= int_value) && (max_value >= int_value))
			{
			/* The value falls within the specified		*/
			/* range. Set error to false.				*/
			*error_ptr = PRGC_FALSE;
			}
		else
			{
			/* The value is out of range. Set error to	*/
			/* true.									*/
			*error_ptr = PRGC_TRUE;
			}
		}
	else
		{
		/* The string does not represent an integer.	*/
		/* Set the return value to 0 and set the error	*/
		/* flag to true.								*/
		int_value = 0;
		*error_ptr = PRGC_TRUE;
		}

	/* Retrun the integer value.						*/
	FRET (int_value);
	}

static void
oms_string_leading_and_trailing_spaces_remove (char* string)
	{
	int		num_leading_spaces = 0;
	int		i, str_len;

	/** Removes leading and trailing spaces from a string	**/

	FIN (oms_string_leading_and_trailing_spaces_remove (string));

	/* Get the length of the string.						*/
	str_len = strlen (string);

	/* first find out the number of leading space characters*/
	for (i = 0; (i < str_len) && (isspace ((unsigned char) string [i])); i++);

	num_leading_spaces = i;

	/* Handle the case where the string contains only spaces*/
	if (num_leading_spaces == str_len)
		{
		/* Make the string a null string.					*/
		*string = '\0';
		FOUT;
		}

	/* The string has atleast one non-space character.		*/
	/* Set all trailing space characters to null characters	*/
	for (i = str_len - 1; isspace ((unsigned char) string [i]); i--)
		{
		/* Set the space character to a null character		*/
		string [i] = '\0';
		}

	/* Calculate the new string length						*/
	str_len = strlen (string + num_leading_spaces);

	/* Shift the rest of the string to the left by the 		*/
	/* number of leading space characters.					*/
	/* Note that the number of characters to be moved is	*/
	/* str_len + 1 (including the trailing null character)	*/
	if (num_leading_spaces > 0)
		{
		memmove (string, string + num_leading_spaces, str_len + 1);
		}

	FOUT;
	}

/*** Global function definitions	***/
OmsT_Sv_Range
oms_sv_range_parse (const char* range_str, OmsT_Sv_Package_Type package_type)
	{
	char				range_str_copy [256];
	char*				hyphen_ptr;
	OmsT_Sv_Range		range;
	Boolean				error;
	OmsT_Sv_Number*	number_ptr;

	/** Function to parse a single range specification.		**/
	/** The range can be specified in one of three formats.	**/
	/** 1) A number specified numerically (e.g. 80)			**/
	/** 2) A hyphen separated range (e.g. 20-80)			**/
	/** 3) A symbolic name (case sensistive) (e.g. http)	**/

	FIN (oms_sv_range_parse (range_str, package_type));

	/* Initialize the package if necessary.					*/
	oms_sv_package_init (package_type);

	/* Create a copy of the string so that we do not change	*/
	/* the original.										*/
	strcpy (range_str_copy, range_str);

	/* Remove leading and trailing spaces.					*/
	oms_string_leading_and_trailing_spaces_remove (range_str_copy);

	/* Check the first character. If it is a digit, it means*/
	/* that the port number has been specified numerically	*/
	if (isdigit ((unsigned char) *range_str_copy))
		{
		/* Look for a -, indicating that it is a range.		*/
		hyphen_ptr = strchr (range_str_copy, '-');

		if (NULL == hyphen_ptr)
			{
			/* Just a single port number.					*/
			range.start_value = range.end_value = oms_string_to_int (range_str_copy,
				oms_sv_min_numbers [package_type], oms_sv_max_numbers [package_type], &error);
			}
		else
			{
			/* It is a port range.							*/
			/* Replace the '-' will a null character.		*/
			/* Also increment hyphen_ptr so that it points	*/
			/* to the end_value string.						*/
			*(hyphen_ptr++) = '\0';

			/* range_str_copy now points to the start	*/
			/* value string.								*/
			range.start_value = oms_string_to_int (range_str_copy,
				oms_sv_min_numbers [package_type], oms_sv_max_numbers [package_type], &error);

			/* If the start value was correctly specified	*/
			/* parse the end value also.					*/
			if (!error)
				{
				range.end_value = oms_string_to_int (hyphen_ptr,
					oms_sv_min_numbers [package_type], oms_sv_max_numbers [package_type], &error);
				}
			}

		/* If there was an error, set the port numbers to	*/
		/* invalid values.									*/
		if (error)
			{
			range.start_value = range.end_value = OMSC_SV_NUMBER_INVALID;
			}
		}
	else
		{
		/* A symbolic port name has been specified.			*/
		/* Look up the port name in the hash table.			*/
		number_ptr = (OmsT_Sv_Number*) prg_string_hash_table_item_get
			(hash_table_array [package_type], range_str_copy);

		if (PRGC_NIL != number_ptr)
			{
			/* Set both the start and end values to the		*/
			/* corresponding port number.					*/
			range.start_value = range.end_value = *number_ptr;
			}
		else
			{
			/* Error. set the port numbers to invalid values*/
			range.start_value = range.end_value = OMSC_SV_NUMBER_INVALID;
			}
		}

	FRET (range);
	}

void
oms_sv_package_mem_free (OmsT_Sv_Package_Type package_type)
	{
	/** Free the memory allocated to all the global		**/
	/** variables used by this package.					**/

	FIN (oms_sv_package_mem_free (package_type));

	/* If the package is not initialized, return		*/
	if (PRGC_NIL == hash_table_array [package_type])
		{
		FOUT;
		}

	/* Free the memory allocated to the hash table.		*/
	prg_string_hash_table_free (hash_table_array [package_type]);

	/* Reset the hash table to PRGC_NIL.				*/
	hash_table_array [package_type] = PRGC_NIL;

	/* Free the memory allocated to the array of port	*/
	/* numbers also.									*/
	if (PRGC_NIL != number_array [package_type])
		{
		prg_mem_free (number_array [package_type]);

		/* Reset the variable to NIL.					*/
		number_array [package_type] = PRGC_NIL;
		}

	FOUT;
	}

void
oms_sv_mapping_table_print (OmsT_Sv_Package_Type package_type)
	{
	PrgT_List*			key_lptr;
	int					i, num_entries;
	char*				ith_symbol_name;
	OmsT_Sv_Number*	ith_number_ptr;

	/** Print out the contents of the port name to		**/
	/** port number mapping hash table.					**/

	FIN (oms_sv_mapping_table_print (void));

	/* Initialize the package if necessary.				*/
	oms_sv_package_init (package_type);

	/* Get the list of keys.							*/
	key_lptr = prg_string_hash_table_keys_get (hash_table_array [package_type]);

	/* Get the number of entries in the list.			*/
	num_entries = prg_list_size (key_lptr);

	/* Print out the number of entries.					*/
	printf ("Number of entries = %d\n", num_entries);
	printf ("======================\n");

	/* Loop through each entry and print it out.		*/
	for (i = 0; i < num_entries; i++)
		{
		/* Get the ith_key.								*/
		ith_symbol_name = (char*) prg_list_access (key_lptr, i);

		/* Lookup the corresponding port number.		*/
		ith_number_ptr = (OmsT_Sv_Number*) prg_string_hash_table_item_get
			(hash_table_array [package_type], ith_symbol_name);

		/* Print out the information.					*/
		printf ("%-15s %4d\n", ith_symbol_name, (int) *ith_number_ptr);
		}

	prg_list_destroy (key_lptr, PRGC_TRUE);

	FOUT;
	}

PrgT_Vector*
oms_sv_range_list_parse (char* range_list_str, OmsT_Sv_Package_Type package_type)
	{
	char*					curr_char_ptr;
	char*					ith_range_spec_str;
	int						vector_size;
	PrgT_Vector*			range_spec_vector;
	Boolean					end_of_string = PRGC_FALSE;
	OmsT_Sv_Range_Spec*	ith_range_spec_ptr;

	/** Parse a space separated list of port ranges.	**/
	/** The return value will be a vector of 			**/
	/** OmsT_Port_Specification structures.				**/

	FIN (oms_sv_range_list_parse (range_list_str));

	/* Initialize the package.							*/
	oms_sv_package_init (package_type);

	/* Estimate the size of the vector required to hold	*/
	/* the list of port ranges.							*/
	vector_size = strlen (range_list_str) / 5 + 1;

	/* Create a vector to hold the return value.		*/
	range_spec_vector = prg_vector_create (vector_size,
		oms_sv_range_spec_free, oms_sv_range_spec_copy);

	/* Initialize curr_char_ptr to point to before the	*/
	/* first character.									*/
	curr_char_ptr = range_list_str - 1;

	do
		{
		/* Ignore any leading whitespace characters.	*/
		while (isspace ((unsigned char) *(++curr_char_ptr)));

		/* If there are trailing spaces after the last	*/
		/* port range, ith_port_range_str would be a	*/
		/* null string. If this is the case, break		*/
		/* out of the loop.								*/
		if ('\0' == *curr_char_ptr)
			{
			break;
			}

		/* curr_char_ptr now points to the start of the	*/
		/* port range string.							*/
		ith_range_spec_str = curr_char_ptr;

		/* Decrement curr_char_ptr so that we perform the*/
		/* isspace check for the first character also.	*/
		--curr_char_ptr;

		/* Locate the end of the port range.			*/
		while (! isspace ((unsigned char) *(++curr_char_ptr)))
			{
			/* If we have reached the end of the string,*/
			/* set the end_of_string flag.				*/
			if ('\0' == *curr_char_ptr)
				{
				end_of_string = PRGC_TRUE;
				break;
				}
			}

		/* Null terminate the current port range string	*/
		*curr_char_ptr = '\0';

		/* Allocate enough memory to hold the port range*/
		ith_range_spec_ptr = (OmsT_Sv_Range_Spec*) prg_pmo_alloc (oms_sv_range_spec_pmh);

		/* Parse the ith port range specification.		*/
		ith_range_spec_ptr->number_range = oms_sv_range_parse (ith_range_spec_str, package_type);

		/* Store a handle to the port range string also	*/
		ith_range_spec_ptr->user_specification = ith_range_spec_str;

		/* Append this entry to the vector.				*/
		prg_vector_append (range_spec_vector, ith_range_spec_ptr);
		}
	while (!end_of_string);

	/* If the vector is empty, free the memory allocated*/
	/* to it and return NIL.							*/
	if (0 == prg_vector_size (range_spec_vector))
		{
		prg_vector_destroy (range_spec_vector, PRGC_FALSE);
		range_spec_vector = PRGC_NIL;
		}

	/* Return the vector of port ranges.				*/
	FRET (range_spec_vector);
	}

/*****************************************************************************************/
/*****************************************************************************************/
/** THE FOLLOWING FUNCTIONS ARE USED TO AID IN CONVERTING AN APPLICATION PORT/PROTOCOL	**/
/** COMBINATION INTO AN APPLICATION NAME FOR USE IN REPORTING PURPOSES.					**/	
/*****************************************************************************************/
/*****************************************************************************************/

static void
oms_sv_app_section_proto_parse (const char* line, Boolean* proto_set_array)
	{
	/** This function parses a section header to determine what transport	**/
	/** protocols are valid in the ensuing block of port mappings.			**/
	FIN (oms_sv_app_section_proto_parse ());

	/* Currently only TCP and UDP are supported.	*/
	proto_set_array [OmsC_Sv_Proto_Tcp] = (strstr (line, "TCP") != PRGC_NIL);
	proto_set_array [OmsC_Sv_Proto_Udp] = (strstr (line, "UDP") != PRGC_NIL);
	
	FOUT;
	}
	
static OmsT_Sv_Reverse_Mapping_Entry*
oms_sv_reverse_mapping_entry_create (int start_val, int end_val, const char* symbol_str)
	{
	static Boolean							first_time = PRGC_TRUE;
	static Pmohandle						pmh;
	OmsT_Sv_Reverse_Mapping_Entry*			entry_ptr;
	
	/** Allocate memory and create an object of given type.	**/
	FIN (oms_sv_reverse_mapping_entry_create ());	

	if (first_time)
		{
		pmh = prg_pmo_define ("OmsT_Sv_Reverse_Mapping", sizeof (OmsT_Sv_Reverse_Mapping_Entry), 32);
		first_time = PRGC_FALSE;
		}

	entry_ptr = (OmsT_Sv_Reverse_Mapping_Entry *) prg_pmo_alloc (pmh);
	entry_ptr->range.start_value 	= start_val;
	entry_ptr->range.end_value 		= end_val;
	entry_ptr->symbol 				= prg_string_copy (symbol_str);

	FRET (entry_ptr);
	}

static void
oms_sv_app_mapping_to_list_add (PrgT_List* mapping_list_array, Boolean* proto_set_array, 
	OmsT_Sv_Reverse_Mapping_Entry* mapping_entry_ptr)
	{
	Boolean							copy_required = PRGC_FALSE;
	int								proto_index;	
	OmsT_Sv_Reverse_Mapping_Entry*	copy_entry_ptr;
	
	/** This function adds a port->app_name mapping into individual lists for each	**/
	/** transport protocol for which this mapping is valid.							**/
	FIN (oms_sv_app_mapping_to_list_add ());

	for (proto_index = 0; proto_index < OmsC_Sv_Proto_Number; proto_index++)
		{
		/* If this mapping is valid for this protocol insert it into the list.	*/
		if (PRGC_TRUE == proto_set_array [proto_index])
			{	
			/* Make a copy of the mapping if needed.	*/
			if (copy_required)
				{
				copy_entry_ptr = oms_sv_reverse_mapping_entry_create (mapping_entry_ptr->range.start_value,
					mapping_entry_ptr->range.end_value, mapping_entry_ptr->symbol);
				}
			else
				{
				/* Use the original this time, but indicate that a copy is required in the next round.	*/
				copy_entry_ptr = mapping_entry_ptr;
				copy_required = PRGC_TRUE;
				}
			
			prg_list_insert_sorted (&(mapping_list_array [proto_index]), copy_entry_ptr, 
				oms_sv_reverse_mapping_compare);
			}
		}

	FOUT;
	}
	
static int
oms_sv_reverse_mapping_compare (const void* a_ptr, const void* b_ptr)
	{
	const OmsT_Sv_Reverse_Mapping_Entry		*a_entry_ptr, *b_entry_ptr;
	
	/** Function used to compare two num->symbol mapping entries.	**/
	/** Used in sort and search functions.							**/
	FIN (oms_sv_reverse_mapping_compare ());

	a_entry_ptr = (OmsT_Sv_Reverse_Mapping_Entry *) a_ptr;
	b_entry_ptr = (OmsT_Sv_Reverse_Mapping_Entry *) b_ptr;

	/* The one with the lower min value must be closer to the head (ascending order).	*/
	if (a_entry_ptr->range.start_value < b_entry_ptr->range.start_value)
		{
		FRET (1);
		}
	else if (a_entry_ptr->range.start_value > b_entry_ptr->range.start_value)
		{
		FRET (-1);
		}
	else
		{
		/* If the start values are same, then the one with the lower end value	*/
		/* must be higher in the list.											*/
		if (a_entry_ptr->range.end_value < b_entry_ptr->range.end_value)
			{
			FRET (1);
			}
		else if (a_entry_ptr->range.end_value > b_entry_ptr->range.end_value)
			{
			FRET (-1);
			}
		else
			{
			/* Both the ranges are identical. The relative position does not matter.	*/
			FRET (0);
			}
		}
	}

				
static Boolean	
oms_sv_app_port_parsing_required (void)
	{
	Boolean				retval;
	static char			path_name [1024] = {'\0'};
	struct stat			stat_buf;
	static time_t		last_parse_timestamp = 0;

	/** Return TRUE if the port - app mapping needs to be rebuilt again.	**/
	FIN (oms_sv_app_port_parsing_required ());

	/* Read in the full path of the file if this is the first time.	*/
	if (path_name [0] == '\0')
		prg_tfile_path_get ("oms_sv_app_port_to_symbol_mappings", PrgC_Tfile_Type_Gdf, path_name, 1024);
	
	stat (path_name, &stat_buf); 

	/* File must be parsed if the timestamp of the file at last parse (NOT time of last parse)	*/
	/* is not the same as the timestamp on the file at this time.								*/
	retval = (last_parse_timestamp != stat_buf.st_mtime);

	/* In case the file has not been changed since last parse, we will be overwriting the 		*/
	/* last_parse_timestamp variable with the same value. Still, this is faster than updating	*/
	/* this value conditionally.																*/
	last_parse_timestamp = stat_buf.st_mtime;
	
	FRET (retval);
	}

static void
oms_sv_app_port_mapping_initialize (PrgT_List* mapping_list_array)
	{
	static Boolean						first_time = PRGC_TRUE;
	int									proto_index, entry_index;
	OmsT_Sv_Reverse_Mapping_Entry*		entry_ptr;
	
	FIN (oms_sv_app_port_mapping_initialize ());
	
	for (proto_index = 0; proto_index < OmsC_Sv_Proto_Number; proto_index++)
		{
		/* Free up old info if it exists. We make the check for first_time since	*/
		/* in that case, there may be junk values in the static variables, which 	*/
		/* should not be considered as valid mappings.								*/
		if ((!first_time) && (PRGC_NIL != app_mapping_array [proto_index]))
			{	
			for (entry_index = 0; entry_index < num_app_mapping_entries [proto_index]; entry_index++)
				{
				entry_ptr = app_mapping_array [proto_index][entry_index];
				prg_mem_free ((void *) entry_ptr->symbol);
				prg_mem_free (entry_ptr);
				}
			}
		app_mapping_array [proto_index] = PRGC_NIL;
		prg_list_init (&(mapping_list_array [proto_index]));
		num_app_mapping_entries [proto_index] = 0;
		}

	FOUT;
	}

static void
oms_sv_app_num_to_symbol_mapping_parse (void)
	{
	char*							line;
	PrgT_List						mapping_list_array [OmsC_Sv_Proto_Number];
	int								num_entries, entry_index, num_lines, line_index, proto_index;
	PrgT_List*						lines_lptr;
	Boolean							protocol_set_array [OmsC_Sv_Proto_Number];
	PrgT_List*						mapping_lptr;

	/** Parse the mappings defined for a particular category (port, dscp etc).	**/
	FIN (oms_sv_app_num_to_symbol_mapping_parse ());

	/* Initialize data structures. There will be one mapping for each transport protocol.	*/
	/* Currently only TCP and UDP are supported.											*/
	oms_sv_app_port_mapping_initialize (mapping_list_array);

	/* The app port to name mappings are defined in a gdf file.	*/
	lines_lptr = prg_gdf_read ("oms_sv_app_port_to_symbol_mappings");

	num_lines = prg_list_size (lines_lptr);

	/* Read the mappings for this category.	*/
	for (line_index = 0; line_index < num_lines; line_index++)
		{
		line = (char *) prg_list_remove (lines_lptr, PRGC_LISTPOS_HEAD);

		/* Ignore comment lines.	*/
		if (*line != '#')
			{
			/* The gdf file is divided into various sections (one for each transport protocol).	*/
			/* Sections can also be defined for combinations of protocols (TCP and UDP). The	*/
			/* start of a section is indicated by the presence of the string "_SECTION_". The	*/
			/* Transport protocols are indicated in the same line in uppercase.					*/
			if (strstr (line, "_SECTION_") != PRGC_NIL)
				{
				/* This line indicates the beginning of a new section. Determine which 	*/
				/* protocols are active in the block of port mappings.					*/
				oms_sv_app_section_proto_parse (line, protocol_set_array);
				}
			else
				{
				/* Characters on a line followed by a '#' are considered comments.	*/
				line = strtok (line, "#");

				oms_sv_num_to_symbol_mapping_add (mapping_list_array, protocol_set_array, line,
					oms_sv_min_numbers [OmsC_Sv_Package_Type_Port],
					oms_sv_max_numbers [OmsC_Sv_Package_Type_Port]);
				}
			}
		prg_mem_free (line);
		}

	prg_mem_free (lines_lptr);

	/* For each protocol, transfer the contents from a list to an array for fast access.	*/
	/* Even though it takes up extra memory, we will store pointers to entries and not the	*/
	/* entries directly in the array. This is done so that we avoid the time overhead of	*/
	/* allocating memory for each entry, doing a deep copy, and freeing the single entries.	*/
	for (proto_index = 0; proto_index < OmsC_Sv_Proto_Number; proto_index++)
		{
		mapping_lptr = &(mapping_list_array [proto_index]);

		num_entries = num_app_mapping_entries [proto_index] = prg_list_size (mapping_lptr);

		if (num_entries > 0)
			{
			app_mapping_array [proto_index] = (OmsT_Sv_Reverse_Mapping_Entry **) prg_mem_alloc (
				num_entries * sizeof (OmsT_Sv_Reverse_Mapping_Entry *));

			for (entry_index = 0; entry_index < num_entries; entry_index++)
				{
				app_mapping_array [proto_index][entry_index] = (OmsT_Sv_Reverse_Mapping_Entry *) 
					prg_list_remove (mapping_lptr, PRGC_LISTPOS_HEAD);
				}
			}
		}

	FOUT;
	}

static void
oms_sv_num_to_symbol_mapping_add (PrgT_List* mapping_list_array, Boolean* proto_set_array, 
	const char* line, int min, int max)
	{
	char								*range_str, *symbol_str, *num_set_str;
	PrgT_List							*token_lptr, *range_lptr, *num_set_lptr;
	OmsT_Sv_Reverse_Mapping_Entry*		mapping_entry_ptr;
	int									num_a, num_b, num_ranges, range_index;
	char*								num_str;
	Boolean								error;				
	
	/** Breaks down one "<num> [- <num>] : <symbol>" line and builds the data structure.	**/
	FIN (oms_sv_num_to_symbol_mapping_add ());
	
	/* The line is of the format "<numbers> : <symbol>".		*/
	/* First break it into the number and symbol strings.		*/
	token_lptr = prg_str_decomp (line, ":");

	/* Check for illegal syntax.	*/
	if 	(prg_list_size (token_lptr) == 2)
		{
		num_set_str = (char *) prg_list_remove (token_lptr, PRGC_LISTPOS_HEAD);
		symbol_str = (char *) prg_list_remove (token_lptr, PRGC_LISTPOS_HEAD);

		/* Multiple numbers or ranges can be specified separated by commas.	*/
		/* Example: num1, num2 - num3, num4 - num5, num6					*/
		num_set_lptr = prg_str_decomp (num_set_str, ",");
		num_ranges = prg_list_size (num_set_lptr);

		for (range_index = 0; range_index < num_ranges; range_index++)
			{
			range_str = (char *) prg_list_remove (num_set_lptr, PRGC_LISTPOS_HEAD);
		
			/* The range string could be a single number or a range.	*/
			range_lptr = prg_str_decomp (range_str, "-");

			/* Check for illegal syntax.	*/
			if (prg_list_size (range_lptr) <= 2)
				{
				num_str = (char *) prg_list_remove (range_lptr, PRGC_LISTPOS_HEAD);
				oms_string_leading_and_trailing_spaces_remove (num_str);
				num_a = oms_string_to_int (num_str, min, max, &error);
				prg_mem_free (num_str);

				/* If a range has been specified, read in the upper bound.	*/
				/* Continue parsing only if we are fine so far.				*/
				if (!error)
					{
					if (prg_list_size (range_lptr) > 0)
						{
						num_str = (char *) prg_list_remove (range_lptr, PRGC_LISTPOS_HEAD);
						oms_string_leading_and_trailing_spaces_remove (num_str);
						num_b = oms_string_to_int (num_str, min, max, &error); 
						prg_mem_free (num_str);
						}
					else
						{
						num_b = num_a;
						}

					/* If we have had no errors so far, build the mapping entry.	*/
					if (!error)
						{
						/* Trim the symbol string.	*/
						oms_string_leading_and_trailing_spaces_remove (symbol_str);
						
						mapping_entry_ptr = oms_sv_reverse_mapping_entry_create (MIN_VAL (num_a, num_b),
							MAX_VAL (num_a, num_b), symbol_str);

						oms_sv_app_mapping_to_list_add (mapping_list_array, proto_set_array, mapping_entry_ptr);
						}
					}
				}
			prg_mem_free (range_lptr);
			prg_mem_free (range_str);
			}	
		prg_mem_free (num_set_lptr);	
		prg_mem_free (symbol_str);
		}

	prg_mem_free (token_lptr);
	
	FOUT;	
	}
	
	
DLLEXPORT void
oms_sv_app_symbol_for_port_get (OpT_Int32 src_port, OpT_Int32 dest_port, OpT_Int32 proto, char* str)
	{
	const OmsT_Sv_Reverse_Mapping_Entry*	entry_ptr = PRGC_NIL;
	int										proto_index;
	
	/** Return the symbol mapped to a particular application port number.	**/
	/** The mappings are defined in oms_sv_app_port_mappings.gdf.			**/	
	FIN (oms_sv_app_symbol_for_port_get ());

	/* If this is the first time the function is called, or if the GDF has changed	*/
	/* since the last time it was parsed, then it needs to be read again.			*/
	if (oms_sv_app_port_parsing_required ())
		{
		oms_sv_app_num_to_symbol_mapping_parse ();
		}

	/* The protocol values currently supported are UDP and TCP. If the calling function	*/
	/* specifies a default ( < 0) value, we default to TCP. If the calling function		*/
	/* specifies a positive number other than TCP or UDP, the value cannot be resolved	*/
	/* into any symbol and we return "Unknown".											*/
	
	/* The protocol value used by the calling function is the standard IP protocol value	*/
	/* that is used in the IP header. This needs to be translated into an array index for	*/
	/* lookup purposes.																		*/
	if ((proto < 0) || (IPC_PROTOCOL_TCP == proto))
		proto_index = OmsC_Sv_Proto_Tcp;
	else if (IPC_PROTOCOL_UDP == proto)
		proto_index = OmsC_Sv_Proto_Udp;
	else
		proto_index = OmsC_Sv_Proto_Number; 	/* invalid value.	*/	

	/* Perform a search in the array if we have a valid mapping for this protocol.	*/
	if ((proto_index < OmsC_Sv_Proto_Number) && (app_mapping_array [proto_index] != PRGC_NIL))
		{
		/* First try the source port.	*/
		entry_ptr =  oms_sv_num_to_symbol_mapping_search (app_mapping_array [proto_index],
			src_port, 0, (num_app_mapping_entries [proto_index] - 1));

		/* If the source port has not mapped to anything, try the dest port.	*/
		if (PRGC_NIL == entry_ptr)
			{
			entry_ptr =  oms_sv_num_to_symbol_mapping_search (app_mapping_array [proto_index],
				dest_port, 0, (num_app_mapping_entries [proto_index] - 1));
			}
		}

	if (entry_ptr != PRGC_NIL)
		{
		oms_string_to_upper (entry_ptr->symbol, str);
		}
	else
		{
		strcpy (str, "Unknown");
		}

	FOUT;
	}

static const OmsT_Sv_Reverse_Mapping_Entry*
oms_sv_num_to_symbol_mapping_search (OmsT_Sv_Reverse_Mapping_Entry** entry_array, OpT_Int32 number,
	int low_bound, int high_bound)
	{
	int								middle;
	
	/** Perform a binary search for a range that contains the given number.	**/
	
	FIN (oms_sv_num_to_symbol_mapping_search ());

	/* Check to see if we have exhausted all elements in the table.	*/
	if (low_bound > high_bound)
		{
		FRET (PRGC_NIL);
		}
		
	middle = (low_bound + high_bound) / 2;
	
	/* Check to see if this number falls in the range.	*/
	if ((number >= entry_array [middle]->range.start_value) &&
	   (number <= entry_array [middle]->range.end_value))
		{
		FRET ((entry_array [middle]));
		}
	else
		{
		/* Continue the search in the appropriate half.	*/
		if (number < entry_array [middle]->range.start_value)
			{
			FRET (oms_sv_num_to_symbol_mapping_search (entry_array, number, low_bound, middle - 1));
			}
		else
			{
			FRET (oms_sv_num_to_symbol_mapping_search (entry_array, number, middle + 1, high_bound));
			}
		}
	}
#if 0
static void
oms_sv_app_num_to_symbol_mapping_print (void)
	{
	int		ith_entry, ith_proto;
	
	/** Go through app port number to symbol mappings and print out entries.	**/
	/** Useful for debugging purposes.											**/
	FIN (oms_sv_app_num_to_symbol_mapping_print ());

	for (ith_proto = 0; ith_proto < OmsC_Sv_Proto_Number; ith_proto++)
		{
		if (app_mapping_array [ith_proto]  == PRGC_NIL)
			{
			printf ("NO APP PORT NUMBER -> NAME ENTRIES FOR PROTOCOL %d \n\n", ith_proto);
			}
		else
			{
			printf ("APP PORT 	---->	NAME FOR PROTOCOL %d \n\n", ith_proto);
			for (ith_entry = 0; ith_entry < num_app_mapping_entries [ith_proto]; ith_entry++)
				{
				printf ("%d - %d 	---> %s\n", 
					app_mapping_array [ith_proto][ith_entry]->range.start_value,
					app_mapping_array [ith_proto][ith_entry]->range.end_value,
					app_mapping_array [ith_proto][ith_entry]->symbol);
				}
			}
		}
	FOUT;
	}
#endif
DLLEXPORT void
oms_sv_dscp_symbol_for_number_get (OpT_Int32 number, char* str)
	{
	int			ith_dscp, dscp_val;
	
	/** Given the integer value of the ToS byte (all 8 bits), this function	**/
	/** returns the name of the DSCP associated with it.					**/
	FIN (oms_sv_dscp_symbol_for_number_get ());

	/* Loop through the array of DSCP names to value mapping and pick the	*/
	/* one with the given number.											*/
	for (ith_dscp = 0; ith_dscp < OMSC_SV_DSCP_SYMBOL_MAPPING_TABLE_SIZE; ith_dscp++)
		{
		/* The input for this function is the entire TOS byte whereas the DSCP	*/
		/* mapping table contains the decimal value of the first six bits only.	*/
		/* Therefore, the input value must be right shifted by two before 		*/
		/* comparison.															*/
		dscp_val = number >> 2;
		if (dscp_symbol_mapping_table [ith_dscp].value == dscp_val)
			{
			strcpy (str, dscp_symbol_mapping_table [ith_dscp].symbol);
			FOUT;
			}
		}

	strcpy (str, "Unknown");
	FOUT;
	}

static void
oms_string_to_upper (const char* orig_str, char* copy_str)
	{
	int 			index = 0;
	
	/** Converts all alphabetic characters to upper case.	**/
	FIN (oms_string_to_upper ());


	while (*(orig_str + index) != '\0')
		{
		*(copy_str + index) = toupper (*(orig_str + index));
		index++;
		}
	*(copy_str + index) = '\0';

	FOUT;
	}
	
