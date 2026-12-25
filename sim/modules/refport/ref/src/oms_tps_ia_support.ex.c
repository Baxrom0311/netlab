/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_tps_ia_support.ex.c (3622 bytes, 124 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_tps_ia_support.h							*/
/*	functions that support TPS - Inter-arrival	*/
/*  distribution string						 	*/

/***************************************/
/*       Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      */
/*    7255 Woodmont Av., Suite 250     */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.        */
/***************************************/

/* Define symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opnet.h"
#include "oms_string_support.h"
#include "oms_tps_ia_support.h"

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

OMSC_EXPORT char *
oms_tps_ia_oms_dist_str_get (const char * tps_dist_str)
	{
	char *			dist_str = OPC_NIL;
	char			tmp_buf [256];
	Prg_List *		dist_string_lptr;
	char *			dist_name_str = PRGC_NIL;
	char *			dist_arg0_str = PRGC_NIL;
	char *			dist_arg1_str = PRGC_NIL;
	char *			tmp1_str = PRGC_NIL;
	int				input_arg_count;
	int				arg_i;
	
	/** Function that converts the TPS string of the form	**/
	/**   TPS (<arg0>) <dist> (<arg0> [, <arg1>])			**/
	/** to a string format expected by OMS dist package		**/
	/**  <dist> (<arg0> [, <arg1>])							**/
	/** The caller has the responsibility of freeing the	**/
	/** memory allocated for the return string.				**/
	FIN (oms_tps_ia_oms_dist_str_get (tps_dist_str));

	/* Check the input value. Determine the components of the supplied string.	*/
	dist_string_lptr = prg_str_decomp (tps_dist_str, "(,)");

	if ((input_arg_count = prg_list_size (dist_string_lptr)) < 1)
		{
		strcpy (tmp_buf, tps_dist_str);
		}
	else
		{
		/* Strip leading and trailing spaces from all the strings	*/
		for (arg_i = 0; arg_i < input_arg_count; arg_i++)
			{
			tmp1_str = (char *) op_prg_list_access (dist_string_lptr, arg_i);
			oms_string_leading_and_trailing_spaces_remove (tmp1_str);
			}

		/* Get the dist name or the TPS keyword	*/
		dist_name_str = (char *) prg_list_remove (dist_string_lptr, 0);
		input_arg_count--;

		/* Check if string is of form: TPS (<arg>) <dist> (<arg0> [, <arg1>])	*/
		if (strcmp (dist_name_str, "TPS") == 0)
			{
			prg_mem_free (dist_name_str);

			/* read the TPS argument	*/
			if (input_arg_count > 0)
				{
				prg_mem_free (prg_list_remove (dist_string_lptr, 0));
				input_arg_count--;
				}
			
			/* Read the distribution string	*/
			dist_name_str = PRGC_NIL;
			if (input_arg_count > 0)
				{
				dist_name_str = (char *) prg_list_remove (dist_string_lptr, 0);
				input_arg_count--;
				}
			}

		if (dist_name_str == PRGC_NIL || input_arg_count <= 0)
			{
			strcpy (tmp_buf, tps_dist_str);
			}
		else
			{
			/* get the first argument	*/
			dist_arg0_str = (char *) prg_list_remove (dist_string_lptr, 0);

			/* get the second argument	*/
			if (--input_arg_count > 0)
				{
				dist_arg1_str = (char *) prg_list_remove (dist_string_lptr, 0);
				sprintf (tmp_buf, "%s (%s, %s)", dist_name_str, dist_arg0_str, dist_arg1_str);
				}
			else
				sprintf (tmp_buf, "%s (%s)", dist_name_str, dist_arg0_str);	
			}

		if (dist_name_str != PRGC_NIL)	prg_mem_free (dist_name_str);
		if (dist_arg0_str != PRGC_NIL)	prg_mem_free (dist_arg0_str);
		if (dist_arg1_str != PRGC_NIL)	prg_mem_free (dist_arg1_str);
		}

	/* Free the decomp list	*/
	op_prg_list_free (dist_string_lptr);
	op_prg_mem_free (dist_string_lptr);

	dist_str = (char *) op_prg_mem_alloc (strlen (tmp_buf) + 1);
	if (dist_str != OPC_NIL)
		strcpy (dist_str, tmp_buf);

	FRET (dist_str);
	}

