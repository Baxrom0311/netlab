/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\prg_color.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/prg_color.h (2181 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * The prg colour procedures. Included by ovis_base.h:17; the colour type and PRGC_COLOR_RGB are
 * what the ovis headers use.
 */
/* prg_color.h */
/* Color handling functions */

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_PRG_COLOR_H
#define HDR_PRG_COLOR_H

#ifndef HDR_PRG_H
#include "prg.h"
#endif

#if defined (__cplusplus)
extern "C" {
#endif


#define  PRGC_COLOR_UNDEFINED_VALUE        -1
#define  PRGC_COLOR_UNDEFINED_STRING       "undefined"

/***** Data types *****/

/* Base color type */
typedef int				PrgT_Color;

/* Each color component is a value in [0-255]range */
typedef unsigned char	PrgT_Color_Component;


/* Color manipulations */

/* Color <-> RGB components */ 
PRG_IMPORT PrgT_Compcode
prg_color_to_rgb (PrgT_Color color, PrgT_Color_Component * r_ptr,
	PrgT_Color_Component * g_ptr, PrgT_Color_Component * b_ptr);

PRG_IMPORT PrgT_Color
prg_color_from_rgb (PrgT_Color_Component r,
	PrgT_Color_Component g, PrgT_Color_Component b);

/* Color <-> HLS components. */
/* Hue, lightness & saturation are from 0.0 to 1.0 */
/* Hue: 0 & 1 = red, 0.33 = green, 0.66 = blue */
PRG_IMPORT PrgT_Compcode
prg_color_to_hls (PrgT_Color color, double * h_ptr, double * l_ptr, double * s_ptr);

PRG_IMPORT PrgT_Color
prg_color_from_hls (double h, double l, double s);

/* Color <-> string representation conversion */
PRG_IMPORT PrgT_Compcode
prg_color_to_string (PrgT_Color color, char * name_buffer, size_t buffer_size);

PRG_IMPORT PrgT_Color
prg_color_from_string (const char * color_name);

/* Color <-> HTML spec string (#RRGGBB) conversion */

/* html_spec_buffer expected to be at least 8 bytes long */
PRG_IMPORT PrgT_Compcode
prg_color_to_html_spec (PrgT_Color color, char * html_spec_buffer);

PRG_IMPORT PrgT_Color
prg_color_from_html_spec (const char * html_spec);
	
/* Macro for static color initialization from RGB components */
#define PRGC_COLOR_RGB(r,g,b)\
	(0x40000000 | ((r) << 16) | ((g) << 8) | (b))
	

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif
