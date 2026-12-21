/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/tr/tr_support.ex.c (4381 bytes, 144 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** tr_support.ex.c							**/
/**	Token Ring Model Support package.		**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* ---- (SECTION_INC) Include Directives ---- */
#include <opnet.h>
#include "tr_support.h"

/* ---- (SECTION_GD) Global Data ---- */

/* Global variable to ensure that the transmission 		*/
/* efficiency simulation attribute is accessed just once*/
int 		Tr_Tx_Accelerate 	= 1;
Boolean 	Tx_efficiency_read  = OPC_FALSE;

/* Variables to help measure global media access delay.	*/
Boolean		tr_mac_delay_measurement = OPC_FALSE;
double		tr_token_wait_start_time = 0.0;
double		tr_total_packets_in_system = 0.0;

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

TrT_Sim_Eff_Mode
tr_sim_eff_mode_determine ()
	{
	int							tr_sim_eff_status = 1;
	static Boolean      		tr_sim_eff_mode_determined = OPC_FALSE;
	static TrT_Sim_Eff_Mode		tr_sim_eff_mode;

	/**	Obtain the TR Simulation Efficiency Attribute. The TR	**/
	/**	simulation attribute value, if it is specified.  The	**/
	/**	possible values are:									**/
	/**	1. "Token Acceleration": Using this mode, token passing	**/
	/**	   is not explicitly modeled (ON BY DEFAULT.)			**/
	/**	2. "Transmission Efficiency": Using this mode, the 		**/
	/**	   transmission acceleration mechanism is used.  The	**/
	/**	   packets are delivered to the destination module		**/
	/**	   without using the links.  This efficiency technique	**/
	/**	   has the side-effect of losing the packet animation	**/
	/**	   capability and to probe link/transceiver statistics.	**/
	FIN (tr_sim_eff_mode_determine ());

	/*	If the simulation efficiency has not been determined	*/
	/*	determine its value.									*/
	if (tr_sim_eff_mode_determined == OPC_FALSE)
		{
		/*	Set a flag to indicate that this value has been		*/
		/*	determined.											*/
		tr_sim_eff_mode_determined = OPC_TRUE;

		/*	Initialize the variable used to determine whether 	*/
		/*	any TR Simulation Efficiency feature is being used.	*/
		tr_sim_eff_status = 1;

		/*	Obtain the value of the simulation attribute "TR 	*/
		/*	Sim Efficiency Mode", if specified.					*/
		if (op_ima_sim_attr_exists ("TR Transmission Efficiency") == OPC_TRUE)
			{
			/* The simulation attribute has been specified a value.	*/
			op_ima_sim_attr_get (OPC_IMA_INTEGER, "TR Transmission Efficiency", &tr_sim_eff_status);
			}

		if (tr_sim_eff_status == 0)
			{
			/*	All of the simulation efficiency modes are enabled.	*/
			tr_sim_eff_mode = TrC_No_Sim_Efficiency;
			}
		else
			{
			/*	All the simulation efficiency modes are disabled.	*/
			tr_sim_eff_mode = TrC_Trans_Efficiency;
			}
		}

	/*	Return the value of the simulation efficiency mode.			*/
	FRET (tr_sim_eff_mode);
	}

Boolean
tr_is_port_connected (Objid xmtr_objid)
	{
	int			link_count;

	/**	Determines if a link exists for the specified	**/
	/**	transmitter objid.  This denotes whether the	**/
	/**	port is connected (i.e., active)				**/
	FIN (tr_is_port_connected ());

	/*	Determine the count of links associated with	*/
	/*	the specified transmitter object.				*/
	link_count = op_topo_assoc_count (xmtr_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKDUP);

	if (link_count == 1)
		{
		/*	There exists a link which connects to the	*/
		/*	specified transmitter.						*/
		FRET (OPC_TRUE);
		}
	else
		{
		/*	A link does not connect this transmitter	*/
		/*	with any link.  This is an inactive port.	*/
		FRET (OPC_FALSE);
		}
	}

void
tr_start_measuring_mac_delay ()
	{
	/** Marks the time at which a given packet in the system    **/
	/** starts waiting for a token.                             **/
	FIN (tr_start_measuring_mac_delay ());
				 
	if (tr_mac_delay_measurement == OPC_FALSE)
		{
		tr_mac_delay_measurement = OPC_TRUE;
		tr_token_wait_start_time = op_sim_time ();
		}

	FOUT;
	}

double
tr_stop_measuring_mac_delay ()
	{
	double      mac_delay = 0.0;
		 
	FIN (tr_stop_measuring_mac_delay ());
			  
	tr_mac_delay_measurement = OPC_FALSE;
	mac_delay = op_sim_time () - tr_token_wait_start_time;
					   
	FRET (mac_delay);
	}

/* ---- (SECTION_ICP) Internally Callable Procedures ---- */
