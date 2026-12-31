/* Finding K243: vos.h read before opnet.h is read in the reference's optimised-kernel mode too.
 *
 * PROVENANCE: ours. The include order is fc/fc_rtebrowse_supp.ex.c's (:12-15): prg_mapping.h first,
 * which reaches vos.h through include/prg_types.h before anything has said VOSD_NO_FIN. vos.h's
 * include guard makes that first reading final, so until 2026-12-31 such a file's FIN and FRET were
 * the kernel's call-stack tracing and referred to VosI_Globals and
 * Vos_Error_Fstack_Discrepancy_Detected, which this kernel does not have: fc_trans and fc_rtebrowse
 * stopped at link in the bulk census. RED on main b22e78b5: the #error below. */
#include <prg_mapping.h>

#if !defined (VOSD_NO_FIN)
#error "vos.h was read in its call-stack tracing mode: VOSD_NO_FIN is not set before the first header (finding K243)"
#endif

#include <opnet.h>

#include "k243_vos_mode_probe.h"

int
nlk243_fin_fret (int x)
	{
	FIN (nlk243_fin_fret (x));

	FRET (x + 1);
	}
