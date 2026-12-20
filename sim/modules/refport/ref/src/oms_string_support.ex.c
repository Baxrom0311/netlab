/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_string_support.ex.c (15625 bytes, dated
 * 2008-01-21). Not our work. Used under the permission recorded in sim/CONTRACT.md. The only
 * change is this header; the C below is byte-for-byte the reference's.
 *
 * Taken because ip/ip_addr_v4.ex.c needs three of its procedures -- oms_string_char_count,
 * oms_string_to_int and oms_string_white_space_trim -- and they were the only symbols in that
 * file's link closure this product did not already provide. It needs nothing but libc itself.
 */
/****************************************/
/*      Copyright (c) 1986-2008		*/
/*      by OPNET Technologies, Inc.    	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#include	<opnet.h>
#include 	<string.h>
#include	<stdlib.h>
#include	<ctype.h>
#include	<errno.h>
#include	<stdlib.h>
#include	"oms_string_support.h"

/* To catch errors from strtol.		*/
DLLEXPORT int errno;

void
oms_string_leading_and_trailing_spaces_remove (char* string)
	{
	int		num_leading_spaces = 0;
	int		i;
   	size_t	str_len;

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
	for (i =(int) str_len - 1; isspace ((unsigned char) string [i]); i--)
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


char *
oms_string_white_space_trim (char *str)
    {
    int                     index;
    int                     new_index;
    size_t                  string_length;

    /* Return a new string with chars from original     */ 
    /* but without the white spaces                     */
    FIN (oms_string_white_space_trim (str));

    /* Get the string length                            */
    string_length = strlen (str);
    
    index = 0; new_index = 0;
    while (index < string_length)
        {
        if (!isspace ((unsigned char) str [index]))
            {
            str [new_index] = str [index];
            new_index++;
            }
        index++;
        }
    str [new_index] = '\0';

    FRET (str);
    }

char*
oms_string_shorten (char* long_string, int max_length)
	{
	size_t				string_length;

	/** This function returns a shortened form of the string	**/
	/** passed to it. It replaces the initial part of the string**/
	/** with an ellipsis to make sure the entire length of the	**/
	/** string is no greater than max_length. The passed string	**/
	/** will be modified while doing this. If the string is not	**/
	/** longer that the specified length, it is returned		**/
	/** unchanged, this function does not do any padding.		**/
	/** this function is useful for printing out hierarchical	**/
	/** names of objects.										**/
	FIN (oms_string_shorten (long_string, max_length));

	/* Get the length of the string.							*/
	string_length = strlen (long_string);

	/* If it is already short enough, no need to do anything.	*/
	if (string_length <= max_length)
		{
		/* No need to do anything.								*/
		FRET (long_string);
		}
	
	/* Increment the pointer so that the string it points to is	*/
	/* of the right length.										*/
	long_string += (string_length - max_length);

	/* Put an ellispis at the begining to indicate that the		*/
	/* the name has been shortened.								*/
	long_string [0] = '.';
	long_string [1] = '.';
	long_string [2] = '.';

	/* return a pointer to the portion of the string starting 	*/
	/* at the ellipsis.											*/
	FRET (long_string);
	}

int
oms_string_char_count (const char* string, char character)
	{
	int				i;
	size_t		   	string_length;
	int				num_occurances = 0;

	/** Counts the number of occurances of a particular	**/
	/** character in a given string.					**/

	FIN (oms_string_char_count (string, character));

	
	/* Find out the length of the string.				*/
	string_length = strlen (string);

	/* Loop through the characters in the string and	*/
	/* increment num_occurances every time we			*/
	/* encounter the specified character.				*/
	for (i = 0; i < string_length; i++)
		{
		if (string [i] == character)
			{
			/* We found a match. Increment the number	*/
			/* of occurances.							*/
			++num_occurances;
			}
		}

	/* Return the number of occurances.					*/
	FRET (num_occurances);
	}

int
oms_string_compare (const char* s1, const char* s2, OpT_uInt32 options)
	{
	int				result;
	char			s1_copy [OMSC_STRING_MAX_LEN];
	char			s2_copy [OMSC_STRING_MAX_LEN];

	/** Compare the two strings s1 and s2 and returns	**/
	/** an integer greater than, equal to, or less than	**/
	/**	0 depending on whether s1 is greater than, equal**/
	/** to or less than s2.								**/
	/** The options argument is a bit mask that controls**/
	/** the behavior of this function. Possible values	**/
	/** listed below.									**/
	/** OMSC_STRING_CMP_CASE_INSENSITIVE				**/
	/** OMSC_STRING_CMP_TRIM_WHITESPACE					**/

	FIN (oms_string_compare (s1, s2, options));

	/* If the trim white space option is enabled, remove*/
	/* leading an trailing white space characters first.*/
	if (options & OMSC_STRING_CMP_TRIM_WHITESPACE)
		{
		/* Create local copies of the strings.			*/

		/* Protect against strings that are larger than	*/
		/* OMSC_STRING_MAX_LEN characters.				*/

		/* Use strncpy and null terminate the			*/
		/* resulting string.							*/
		strncpy (s1_copy, s1, OMSC_STRING_MAX_LEN);
		s1_copy [OMSC_STRING_MAX_LEN - 1] = '\0';

		/* Copy the second string also.					*/
		strncpy (s2_copy, s2, OMSC_STRING_MAX_LEN);
		s2_copy [OMSC_STRING_MAX_LEN - 1] = '\0';

		/* Trim white space.							*/
		oms_string_leading_and_trailing_spaces_remove (s1_copy);
		oms_string_leading_and_trailing_spaces_remove (s2_copy);

		/* We should now compare the local copies.		*/
		s1 = s1_copy;
		s2 = s2_copy;
		}

	/* If the case insensitive option is enabled, call	*/
	/* the platform specific function that will perform	*/
	/* case insensitive string comparison.				*/
	if (options & OMSC_STRING_CMP_CASE_INSENSITIVE)
		{
#ifdef HOST_PC_INTEL_WIN32
		/* On Windows the function is _stricmp			*/
		result = _stricmp (s1, s2);
#else
		/* On Solaris the function is strcasecmp		*/
		result = strcasecmp (s1, s2);
#endif
		}
	else
		{
		/* Case sensistive string comparison. Use strcmp*/
		result = strcmp (s1, s2);
		}

	/* Return the result of the comparison.				*/
	FRET (result);
	}

int
oms_string_compare_proc (const void* str1, const void* str2)
	{
	/** This function is a wrapper to strcmp. The only	**/
	/** difference is that its argumets are declared as	**/
	/** void* instead of char*. So it can be used as	**/
	/** as the comparator function in the list package	**/
	/** etc.											**/

	FIN (oms_string_compare (str1, str2));

	FRET (strcmp ((const char*) str1, (const char*) str2));
	}

int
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
			*error_ptr = OPC_FALSE;
			}
		else
			{
			/* The value is out of range. Set error to	*/
			/* true.									*/
			*error_ptr = OPC_TRUE;
			}
		}
	else
		{
		/* The string does not represent an integer.	*/
		/* Set the return value to 0 and set the error	*/
		/* flag to true.								*/
		int_value = 0;
		*error_ptr = OPC_TRUE;
		}

	/* Retrun the integer value.						*/
	FRET (int_value);
	}

double
oms_string_to_double_unlocalize (const char* string)
	{
	double		double_value;
	char*		locale_ptr;

	/**   This function will establish a POSIX/C locale and   **/
	/**   call standard atof to translate a string to double  **/
    /**   value                                               **/

	FIN (oms_string_to_double_unlocalize (string));

	/* Start a POSIX/C locale since atof is locale sensitive */
	locale_ptr = prg_string_posix_locale_begin ();    

	/* Call standard atof to translate a string to double */
	double_value = atof (string);

	/* Set back the original locale */
	prg_string_posix_locale_end (locale_ptr);

	/* return the double value */
	FRET (double_value);
	}

char*
oms_string_prune (char* string, int max_length, OmsT_String_Prune_Side side)
	{
	size_t		curr_length;
	int			center_index;
	int			num_removed_chars;

	/** Trims a long string to the specified length.	**/
	/** The side on which trimming is to be done can	**/
	/** be specified.									**/

	FIN (oms_string_prune (string, max_length, side));

	/* Get the current length of the string.			*/
	curr_length = strlen (string);

	/* Special case: If the current length is less than	*/
	/* max_length, there is nothing to be done.			*/
	if (curr_length <=  max_length)
		{
		FRET (string);
		}

	/* The pruned part of the string will be replaced	*/
	/* with an ellipsis. Handle the special case where	*/
	/* max_length is too small to hold the ellipsis		*/
	/* itself.											*/
	if (max_length <= 3)
		{
		/* The string will contain only the ellipsis.	*/
		memset (string, '.', max_length);
		FRET (string);
		}

	/* The number of characters to be removed will be	*/
	/* difference between the current length and the	*/
	/* max length.										*/

	switch (side)
		{
		case OmsC_String_Prune_Left:
			/* Insert an ellipsis at the beginning of	*/
			/* the string.								*/
			memset (string, '.', 3);

			/* Get the number of characters to be		*/
			/* removed.									*/
			num_removed_chars = ((int)curr_length) - max_length + 3;

			/* Shift the remaining characters and the	*/
			/* trailing null character to the left by	*/
			/* curr_length - max_length.				*/
			memmove (string + 3, string + num_removed_chars, curr_length - num_removed_chars + 1);
			break;

		case OmsC_String_Prune_Right:
			/* Insert an ellipsis at the end of the		*/
			/* string.									*/
			strcpy (string + max_length - 3, "...");
			break;

		case OmsC_String_Prune_Center:
			/* Get the index at which the center . of	*/
			/* the ellipsis should be.					*/
			center_index = max_length / 2;

			/* Insert an ellipsis at the center.		*/
			memset (string + center_index - 1, '.', 3);

			/* Now shift the part of the string to the	*/
			/* right of the ellipsis.					*/
			memmove (string + center_index + 2, string + center_index + 2 + curr_length - max_length,
				max_length - center_index - 1);

			break;

		}

	/* Return the pruned string.						*/
	FRET (string);
	}

/* The following functions convert integers into unique	*/
/* strings. The string is actually a reverse hexa-		*/
/* decimal notation, useful for creating hash keys from	*/
/* integers. The functions are much more efficient than	*/
/* using sprintf. These functions assume that the 	 	*/
/* calling function has allocated sufficient memory to	*/
/* store the string.									*/

static const char hex_digit_lookup_array[] = "0123456789ABCDEF";

int
oms_string_reverse_hex_from_uint32 (char* str, OpT_uInt32 num)
	{
	const OpT_uInt32	four_bit_mask 	= 0xf;
	int					index			= 0;
	
	/** This function takes in an unsigned 32 bit integer and	**/
	/** returns the reverse hex notation for the number.		**/
	/** It is an efficient way to convert integers into unique	**/
	/** strings, for use as hash keys etc.						**/
	FIN (oms_string_reverse_hex_from_uint32 (str, num));
	
	do
		{
		/* Mask the integer with a 4 bit mask and represent	*/
		/* those four bits using a hexadecimal digit		*/
		/* character.										*/
		str [index] = hex_digit_lookup_array [num & four_bit_mask];
		++index;

		/* Shift the integer to the right by 4 bits.		*/
		num = num >> 4;
		}
	
	while (num);

	/* Null terminate the string.							*/
	str [index] = '\0';

	/* Return the length of the string.						*/
	FRET (index);
	}

int 
oms_string_reverse_hex_from_int32 (char* str, OpT_Int32 num)
	{
	int		length_of_sign	= 0;
	int		string_length  	= 0;	
	/** This function takes in an unsigned 32 bit integer and	**/
	/** returns the reverse hex notation for the number.		**/
	/** It is an efficient way to convert integers into unique	**/
	/** strings, for use as hash keys etc. If the number is		**/
	/** negative, then a "-" sign is prepended to the string.	**/
	FIN (oms_string_reverse_hex_from_int32 (str, num));
	
	/* If the integer is negative, then prepend a "-" sign.	*/
	if (num < 0)
		{
		str [0] = '-';
		num = -num;
		str++;
		length_of_sign = 1;
		}
	
	/* Get the hex value of the number is the rest of the string.	*/
	string_length = oms_string_reverse_hex_from_uint32 (str, num);
	
	FRET (string_length + length_of_sign); 
	}

int 
oms_string_reverse_hex_from_uint64 (char* str, OpT_uInt64 num)
	{
	const OpT_uInt64	four_bit_mask 	= 0xf;
	int					index			= 0;
		
	/** This function takes in an unsigned 64 bit integer and	**/
	/** returns the reverse hex notation for the number.		**/
	/** It is an efficient way to convert integers into unique	**/
	/** strings, for use as hash keys etc.						**/
	FIN (oms_string_reverse_hex_from_uint64 (str, num));
	
	do
		{
		/* Mask the integer with a 4 bit mask and represent	*/
		/* those four bits using a hexadecimal digit		*/
		/* character.										*/
		str [index] = hex_digit_lookup_array [num & four_bit_mask];
		++index;

		/* Shift the integer to the right by 4 bits.		*/
		num = num >> 4;
		}
	
	while (num);

	/* Null terminate the string.							*/
	str [index] = '\0';

	/* Return the length of the string.						*/
	FRET (index);
	}

int 
oms_string_reverse_hex_from_int64 (char* str, OpT_Int64 num)
	{
	int		length_of_sign	= 0;
	int		string_length  	= 0;	

	/** This function takes in an unsigned 64 bit integer and	**/
	/** returns the reverse hex notation for the number.		**/
	/** It is an efficient way to convert integers into unique	**/
	/** strings, for use as hash keys etc. If the number is		**/
	/** negative, then a "-" sign is prepended to the string.	**/
	FIN (oms_string_reverse_hex_from_int64 (str, num));
	
	/* If the integer is negative, then prepend a "-" sign.	*/
	if (num < 0)
		{
		str [0] = '-';
		num = -num;
		str++;
		length_of_sign = 1;
		}
	
	/* Get the hex value of the number is the rest of the string.	*/
	string_length = oms_string_reverse_hex_from_uint64 (str, num);
	
	FRET (string_length + length_of_sign); 

	}
