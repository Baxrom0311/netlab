/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/wimax_phy_mpath_support.h (7547 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of wimax_attribute_definer, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* wrls_phy_mpath_support.h: Header file for a multipath 	*/
/* multicarrier wireless system. 							*/

/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Prevent multiple includes. */
#ifndef		_WIMAX_PHY_MPATH_SUPPORT_H_INCL_
#define		_WIMAX_PHY_MPATH_SUPPORT_H_INCL_

/* Declare header files */

#if defined (__cplusplus)
extern "C" {
#endif

/**********************************************/
/**** Multipath Channel Data Structures *******/
/**********************************************/

/* Number of Markov states used to   */
/* model the time correlation of the */
/* channel model taps. 			     */
#define MULTIPATHC_NUM_MARKOV_STATES  16

/* The log of the sum of exponentials involved */
/* in EESM is approximated by a piece-wise     */
/* polynomial fits. The number of polynomial   */
/* coefficients is specified in this constant: */
/* 7 coeff = 5 for a degree 4 fit, 2 for a    */
/* linear fit towards infinity. 			   */
#define MULTIPATHC_NUM_EESM_COEFF 7

#define MULTIPATHC_COHERENT_TIME_SECONDS 0.001

/* Define the point (in dB) on the EESM curve where we switch from */
/* plynomial of degree 4 to linear approximation. 				   */
#define MULTIPATHC_EESM_QUAD_TO_LIN_SWITCH 20

/* Channel Models */
typedef enum MultipathT_Channel_Index
	{
	MultipathC_ITU_Ped_A = 0, 
	MultipathC_ITU_Ped_B, 
	MultipathC_ITU_Veh_A, 
	MultipathC_ITU_Veh_B, 
	MultipathC_Channel_Models_Count /* always keep last */
	} MultipathT_Channel_Index; 	

/*System Configuration Type*/
typedef enum MultipathT_System_Config
	{
	MultipathC_SISO = 0, 
	MultipathC_STC_2x1, 
	MultipathC_System_Config_Count /* always keep last */
	} MultipathT_System_Config;

/* Modulations */
typedef enum MultipathT_Modulation_Index
	{
	MultipathC_QPSK = 0, 
	MultipathC_16QAM, 
	MultipathC_64QAM,
	MultipathC_Modulations_Count /* always keep last */
	} MultipathT_Modulation_Index; 

/* Codes */
typedef enum MultipathT_Code_Index
	{
	MultipathC_CC_1_by_2 = 0, 
	MultipathC_CC_3_by_4, 
	MultipathC_CC_2_by_3,
	MultipathC_Codes_Count /* always keep last */
	} MultipathT_Code_Index; 

/* Description of polynomial coefficients used to */
/* approximate the EESM function for each state.  */
/* Currently, we keep seven coefficients: first 5 */
/* for a 4-degree polynomial approximation valid  */
/* within one interval, last 2 for a linear 	  */
/* approximation valid everywhere else. 		  */
typedef enum MultipathT_EESM_Coeff_Type
	{
	MultipathC_EESM_poly4_Coeff_Deg4 = 0, 
	MultipathC_EESM_poly4_Coeff_Deg3, 
	MultipathC_EESM_poly4_Coeff_Deg2, 
	MultipathC_EESM_poly4_Coeff_Deg1, 
	MultipathC_EESM_poly4_Coeff_Deg0,
	MultipathC_EESM_Lin_Coeff_Deg1, 
	MultipathC_EESM_Lin_Coeff_Deg0, 
	MultipathC_EESM_Coefficients_Count  /* always keep last */
	} MultipathT_EESM_Coeff_Type; 

typedef double MultipathT_Tpm_Matrix [MULTIPATHC_NUM_MARKOV_STATES]; 
typedef double MultipathT_Eesm_Matrix [MULTIPATHC_NUM_EESM_COEFF];

/* MultipathT_Channel Model: representation of 		*/
/* a time-varying channel model. A finite Markov 	*/
/* chain is used to model the time variability.     */
/* Besides the Markov chain, the channel model 		*/
/* contains a set of EESM curves, one per state.	*/
typedef struct MultipathT_Channel_Model
	{
	/* Transition probability matrix to model */
	/* the time evolution of the channel. 	  */
	/* The matrix represents an underlying    */
	/* Markov chain; a channel instance will  */
	/* keep a pointer of the current state.   */
	/* double 	tpm[MULTIPATHC_NUM_MARKOV_STATES][MULTIPATHC_NUM_MARKOV_STATES]; */ 
	MultipathT_Tpm_Matrix* tpm; 
	
	/* A collection of EESM functions, one for */
	/* each state of the Markov chain. 		   */
	/* Note that eesm_poly_coeff[<state_index>]*/
	/* is a pointer to an array holding the    */
	/* coefficients of the EESM function for   */
	/* the <state_index> Markov state. 		   */
	/* double 	eesm_poly_coeff[MULTIPATHC_NUM_MARKOV_STATES][MULTIPATHC_NUM_EESM_COEFF]; */
	MultipathT_Eesm_Matrix* eesm_poly_coeff; 
	
	/*Transmit Antenna power normalization factor  */
	/* To maintain the consistency of Power Budget */
	/* when using multiple Transmit Antennas       */
	double *power_norm;
	} MultipathT_Channel_Model; 


/* MultipathT_Channel_Instance: represents an instantiation */
/* of one of the channel models. Each instance contains the */
/* current Markov state (or an index thereof). 				*/
typedef struct MultipathT_Channel_Instance
	{
	/* Each direction of communication has an independent*/
	/* Multipath channel                                 */
	
	/* Reference to the channel model of which           */
	/* the uplink channel is an instance.                */
	MultipathT_Channel_Model*	uplink_model_ptr; 
	
	/* Reference to the channel model of which           */
	/* the downlink channel is an instance.              */
	MultipathT_Channel_Model*	downlink_model_ptr;
	
	/* Index of the current Markov state for uplink.     */
	int		uplink_curr_state_index; 
	
	/* Index of the current Markov state for downlink.   */
	int		downlink_curr_state_index;
	
	/* Index of the current Multipath Model 			*/
	/* (Pedestrian A, Pedestrian B,Vehicular A,			*/
	/*  Vehicular B)									*/
	int multipath_channel_index;
	} MultipathT_Channel_Instance; 


/* MultipathT_MC_Characteristic: represents the information */
/* kept on a per (modulation, coding) pair basis. 			*/
typedef struct MultipathT_MC_Characteristic
	{
	/* EESM empirical fit coefficient, one for each */
	/* (modulation, coding) pair. 					*/
	double beta; 
	
	/* Handle to the error rate curve. Due to the 		*/
	/* EESM approximation, the only error rate curves 	*/
	/* needed are those for a classic AWGN channel. 	*/
	void*  bler_curve_ptr; 
	} MultipathT_MC_Characteristic; 

/* Macros */
#define EESM_COEFFICIENTS_UPLINK(_channel_instance_ptr) (_channel_instance_ptr->uplink_model_ptr->eesm_poly_coeff[_channel_instance_ptr->uplink_curr_state_index])
#define EESM_COEFFICIENTS_DOWNLINK(_channel_instance_ptr) (_channel_instance_ptr->downlink_model_ptr->eesm_poly_coeff[_channel_instance_ptr->downlink_curr_state_index])
#define ANTENNA_CORRECTION_UPLINK(_channel_instance_ptr) (*(_channel_instance_ptr->uplink_model_ptr->power_norm))
#define ANTENNA_CORRECTION_DOWNLINK(_channel_instance_ptr) (*(_channel_instance_ptr->downlink_model_ptr->power_norm))

#define GET_TPM_UPLINK(_channel_instance_ptr) (_channel_instance_ptr->uplink_model_ptr->tpm[_channel_instance_ptr->uplink_curr_state_index])
#define GET_TPM_DOWNLINK(_channel_instance_ptr) (_channel_instance_ptr->downlink_model_ptr->tpm[_channel_instance_ptr->downlink_curr_state_index])


#define GET_CURRENT_STATE_UPLINK(_channel_instance_ptr) (_channel_instance_ptr->uplink_curr_state_index)
#define GET_CURRENT_STATE_DOWNLINK(_channel_instance_ptr) (_channel_instance_ptr->downlink_curr_state_index)



/* Function Prototypes */
void 							wimax_phy_mpath_channel_models_init (void); 
void wimax_phy_mpath_channel_with_bs_info_update (MultipathT_Channel_Instance *mpath_instance_ptr ,int bs_transmitters);
MultipathT_Channel_Instance* 	wimax_phy_mpath_channel_instance_create (Objid mac_objid);
double							wimax_phy_mpath_effective_snr_get (Packet* pkptr, double snr_db ,int *repetition_factor);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
