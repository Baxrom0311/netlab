/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_wireless_support.ex.c (8369 bytes, 210 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for umts_layer1_mgr.
 */
/** Suite support package  			**/
/** for wireless models.			**/

 
/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/***** Header file declarations. *****/
#ifndef _OMS_WIRELESS_SUPPORT_H_INCL_
#include "oms_wireless_support.h"
#endif


/***** Local functions.						******/
static void		oms_wrls_support_angle_to_vector (OP_SIM_CONTEXT_ARG_OPT_COMMA double rad, double theta, double phi, double *x, double *y, double *z);
static void		oms_wrls_support_cross_product (OP_SIM_CONTEXT_ARG_OPT_COMMA double x, double y, double z, double i, double j, double k, double *answer_x, double *answer_y, double *answer_z);
static double	oms_wrls_support_dot_product (OP_SIM_CONTEXT_ARG_OPT_COMMA double x, double y, double z, double i, double j, double k);
static double 	oms_wrls_support_angle_between_vectors (OP_SIM_CONTEXT_ARG_OPT_COMMA double x, double y, double z, double i, double j, double k);


/*** Public functions				***/
Boolean
oms_wrls_support_lookup_phi_theta_get (double tx_x, double tx_y, double tx_z, double rx_x, double rx_y, double rx_z, 
								   double point_theta, double point_phi, double bore_theta, double bore_phi,
								   double* lookup_theta, double* lookup_phi)
	{
	double		dif_x, dif_y, dif_z;	
	double		rx_phi, rx_theta;
	double 		x_axis_x, x_axis_y, x_axis_z;
	double 		y_axis_x, y_axis_y, y_axis_z;
	double 		z_axis_x, z_axis_y, z_axis_z;
	double 		proj_x, proj_y, proj_z;
	double 		z_theta, z_phi;
	double 		temp1, temp2;	
	double 		temp_x, temp_y, temp_z;
	
	/** Given the position coordinates of the tranmitter and	**/
	/** receiver this function returns the values for theta		**/
	/** and phi that will be used for lookup in the antena 		**/
	/** gain tables. The function returns OPC_TRUE if the		**/
	/** lookup phi and theta values are succesfully obtained.	**/
	/** If Tx and Rx are the same, then lookup theta and 		**/
	/** lookup phi are not needed. In that case the function	**/
	/** returns OPC_FALSE. That indicates the caller to 		**/
	/** avoid antenna table lookup and use zero gain 			**/
	/** instead.												**/ 
	FIN (oms_wrls_support_lookup_phi_theta_get ());

	/* Compute the vector from the transmitter to the 		*/
	/* receiver. First check the geocentric system that is 	*/
	/* used by the simulation.								*/
	if (prg_geo_geocentric_reference_get() == PrgC_Geocentric_Left_Sphere)
		{
		dif_x = rx_x - tx_x;
		dif_y = rx_y - tx_y;
		dif_z = rx_z - tx_z;
		point_theta = -point_theta;

		}
	else
		{
		dif_x = rx_y - tx_y;
		dif_y = rx_x - tx_x;
		dif_z = rx_z - tx_z;
		point_theta = point_theta-90;
		}
	
	/* Special case: If transmitter and receiver are the 	*/
	/* same then calculations are unnecessary.  We set 		*/
	/* gain = 0.										    */
	if ((dif_x == 0) && (dif_y == 0) && (dif_z == 0))
		{
		/* No lookup theta and phi values are needed, use	*/
		/* zero gain.										*/
		FRET (OPC_FALSE);
		}

	/* Change theta's range from [-180, 180] to [0, 360]; 	*/	
	if (point_theta < 0)
		{
	    point_theta += 360;
		}
	
	/* Using boresight and pointing ref, generate axes.		*/
	/* First rotate by phi.									*/
	z_theta = point_theta;
	z_phi = point_phi - bore_phi;

	/* Create axes based on intermediate axes.				*/
	/* Create Z axis first.									*/
	oms_wrls_support_angle_to_vector (OP_SIM_CONTEXT_PTR_OPT_COMMA 1, z_theta, z_phi, &z_axis_x, &z_axis_y, &z_axis_z);
	
	/* X axis is phi = 90 degrees from Z.					*/
	oms_wrls_support_angle_to_vector (OP_SIM_CONTEXT_PTR_OPT_COMMA 1, z_theta, z_phi - 90, &x_axis_x, &x_axis_y, &x_axis_z);
	
	/* Y axis is cross product of Z and X (left-handed 		*/
	/* system).												*/
	oms_wrls_support_cross_product (OP_SIM_CONTEXT_PTR_OPT_COMMA z_axis_x, z_axis_y, z_axis_z, x_axis_x, x_axis_y, x_axis_z, &y_axis_x, &y_axis_y, &y_axis_z);

	/* Rotate x and y axes by theta.						*/	
	temp_x = cos(bore_theta * VOSC_NA_DEG_TO_RAD) * x_axis_x + sin(bore_theta * VOSC_NA_DEG_TO_RAD) * y_axis_x;
	temp_y = cos(bore_theta * VOSC_NA_DEG_TO_RAD) * x_axis_y + sin(bore_theta * VOSC_NA_DEG_TO_RAD) * y_axis_y;
	temp_z = cos(bore_theta * VOSC_NA_DEG_TO_RAD) * x_axis_z + sin(bore_theta * VOSC_NA_DEG_TO_RAD) * y_axis_z;
	x_axis_x = temp_x;
	x_axis_y = temp_y;
	x_axis_z = temp_z;
	oms_wrls_support_cross_product (OP_SIM_CONTEXT_PTR_OPT_COMMA z_axis_x, z_axis_y, z_axis_z, x_axis_x, x_axis_y, x_axis_z, &y_axis_x, &y_axis_y, &y_axis_z);
	
	/* Project the transmission vector onto the xy plane to	*/
 	/* calculate theta.										*/
	temp1 = oms_wrls_support_dot_product(OP_SIM_CONTEXT_PTR_OPT_COMMA x_axis_x, x_axis_y, x_axis_z, dif_x, dif_y, dif_z);
	temp2 = oms_wrls_support_dot_product(OP_SIM_CONTEXT_PTR_OPT_COMMA y_axis_x, y_axis_y, y_axis_z, dif_x, dif_y, dif_z);
	proj_x = temp1 * x_axis_x + temp2 * y_axis_x;
	proj_y = temp1 * x_axis_y + temp2 * y_axis_y;
	proj_z = temp1 * x_axis_z + temp2 * y_axis_z;

	/* Normalize the projection vector so number don't get	*/
	/* too big.												*/
	temp1 = sqrt(proj_x * proj_x + proj_y * proj_y + proj_z * proj_z);
	proj_x = proj_x / temp1;
	proj_y = proj_y / temp1;
	proj_z = proj_z / temp1;
	rx_theta = oms_wrls_support_angle_between_vectors (OP_SIM_CONTEXT_PTR_OPT_COMMA x_axis_x, x_axis_y, x_axis_z, proj_x, proj_y, proj_z);
	
	/* Phi is the angle between the z axis and the 			*/
	/* transmission vector.									*/
	rx_phi = oms_wrls_support_angle_between_vectors (OP_SIM_CONTEXT_PTR_OPT_COMMA z_axis_x, z_axis_y, z_axis_z, dif_x, dif_y, dif_z);
		
	/* Since the angle between vectors returns the 			*/
	/* undirected angle between the two vectors We need the	*/
	/* angle between the vector and the y-axis as a			*/
	/* reference.											*/
	if (oms_wrls_support_angle_between_vectors(OP_SIM_CONTEXT_PTR_OPT_COMMA y_axis_x, y_axis_y, y_axis_z, proj_x, proj_y, proj_z) < 90)
		{
		rx_theta = 360 - rx_theta;
		}	
	
	/* Return the lookup phi and theta values.				*/
	*lookup_phi   = rx_phi;
	*lookup_theta = rx_theta;

	/* Indicate that lookup theta and phi were obtained		*/
	/* succesfully.											*/
	FRET (OPC_TRUE);
	}

static void
oms_wrls_support_angle_to_vector (OP_SIM_CONTEXT_ARG_OPT_COMMA double rad, double theta, double phi, double *x, double *y, double *z)
	{
	/** Transform spheric coordinates into x, y, z.	**/
	FIN_MT (oms_wrls_support_angle_to_vector (rad, theta, phi, x, y, z));
	
	*x = rad * cos(VOSC_NA_DEG_TO_RAD * phi) * cos(VOSC_NA_DEG_TO_RAD * theta);
	*y = -1 * rad * cos(VOSC_NA_DEG_TO_RAD * phi) * sin(VOSC_NA_DEG_TO_RAD * theta);
	*z = rad * sin(VOSC_NA_DEG_TO_RAD * phi);
	FOUT;
	}

static void
oms_wrls_support_cross_product (OP_SIM_CONTEXT_ARG_OPT_COMMA double x, double y, double z, double i, double j, double k, double *answer_x, double *answer_y, double *answer_z)
	{
	/** Compute cross product between vectors.	**/
	FIN_MT (oms_wrls_support_cross_product (x, y, z, i, j, k, answer_x, answer_y, answer_z));
	
	*answer_x = y * k - z * j;
	*answer_y = -1 * (x * k - z * i);
	*answer_z = x * j - y * i;
	FOUT;
	}

static double
oms_wrls_support_dot_product (OP_SIM_CONTEXT_ARG_OPT_COMMA double x, double y, double z, double i, double j, double k)
	{
	double answer;
	
	/** Compute dot product between vectors.	**/	
	FIN_MT (oms_wrls_support_dot_product (x, y, z, i, j, k));
	
	answer = x * i + y * j + z * k;
	FRET (answer);
	}

static double 
oms_wrls_support_angle_between_vectors (OP_SIM_CONTEXT_ARG_OPT_COMMA double x, double y, double z, double i, double j, double k)
	{
	double dotproduct;
	
	/** Compute the angle between vectors.		**/
	FIN_MT (oms_wrls_support_angle_between_vectors (x, y, z, i, j, k));
	
	dotproduct = oms_wrls_support_dot_product (OP_SIM_CONTEXT_PTR_OPT_COMMA x, y, z, i, j, k);
	dotproduct = dotproduct / sqrt (x * x + y * y + z * z);
	dotproduct = dotproduct / sqrt (i * i + j * j + k * k);

	/* Sometimes division with floating point makes C think that -1.0000 is	*/
	/* greater than -1 (or vice-versa with 1.0000), which causes acos to be	*/
	/* invalid. If dotproduct is out of range, then correct it.				*/
	if (dotproduct < -1)
		dotproduct = -1;
	else if (dotproduct > 1)
		dotproduct = 1;
	
	FRET (VOSC_NA_RAD_TO_DEG * acos(dotproduct));
	}
