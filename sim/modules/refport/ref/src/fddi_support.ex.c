/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/fddi/fddi_support.ex.c (829 bytes, 32 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */

/****************************************/
/*      Copyright (c) 2006-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include <opnet.h>

static Boolean	Fddi_Tx_Accelerate = OPC_TRUE;

void fddi_tx_accelerate_attr_read (void)
	{
	static Boolean 	first_time = OPC_TRUE;
	FIN (fddi_tx_accelerate_attr_read ());

	if (first_time)
		{
		if (op_ima_sim_attr_exists ("FDDI Transmission Efficiency"))
			op_ima_sim_attr_get (OPC_IMA_INTEGER, "FDDI Transmission Efficiency", &Fddi_Tx_Accelerate);
		}
	FOUT;
	}

Boolean fddi_tx_accelerate (void)
	{
	FIN (fddi_tx_accelerate ());	
	FRET (Fddi_Tx_Accelerate);
	}
