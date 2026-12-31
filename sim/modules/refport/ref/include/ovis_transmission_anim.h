/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\ovis_transmission_anim.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/ovis_transmission_anim.h (7401 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * OVIS transmission animation: the callbacks a client registers on a transmitter channel.
 */
/* ovis_transmission_anim.h */

/****************************************/
/*  	    Copyright (c)  1986-2007			*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

/* C-preprocessor commands to prevent multiple includes */
/* of the same header file.								*/
#ifndef HDR_OVIS_TRANSMISSION_ANIM_H
#define HDR_OVIS_TRANSMISSION_ANIM_H

#include "p_export.h"

#ifndef HDR_OVIS_ENTITY_H
#include "ovis_entity.h"
#endif

#ifndef HDR_P_PK_TYPE_H
#include "p_pk_type.h"
#endif

#ifndef HDR_P_OBJID_TYPE_H
#include "p_objid_type.h"
#endif

#if defined (__cplusplus)
extern "C" {
#endif

/* Base types */
typedef struct OvisT_Transmitter OvisT_Transmitter;
typedef struct OvisT_Receiver OvisT_Receiver;
typedef struct OvisT_Transmission OvisT_Transmission;
typedef struct OvisT_Reception OvisT_Reception;

/* Transmission stages */
typedef enum OvisT_Xmit_Stage
{
	OvisC_Xmit_Stage_Closure,
	OvisC_Xmit_Stage_Chanmatch,
	OvisC_Xmit_Stage_Power,
	OvisC_Xmit_Stage_End_Success,
	OvisC_Xmit_Stage_End_Failure
	
} OvisT_Xmit_Stage;

/* Transmission animation library callbacks common to all types of transmissions */
typedef void*	(*OvisT_Anim_Transmitter_Init_Proc) (OvisT_Transmitter * tx_ptr);
typedef void	(*OvisT_Anim_Transmitter_Destroy_Proc) (OvisT_Transmitter * tx_ptr, void * state_ptr);

typedef void*	(*OvisT_Anim_Receiver_Init_Proc) (OvisT_Receiver * rx_ptr);
typedef void	(*OvisT_Anim_Receiver_Destroy_Proc) (OvisT_Receiver * rx_ptr, void * state_ptr);
	
typedef void*	(*OvisT_Anim_Transmission_Init_Proc) (OvisT_Transmission * xmit_ptr);
typedef void	(*OvisT_Anim_Transmission_Destroy_Proc) (OvisT_Transmission * xmit_ptr, void * state_ptr);

typedef void*	(*OvisT_Anim_Reception_Init_Proc) (OvisT_Reception * rcpt_ptr);
typedef void	(*OvisT_Anim_Reception_Destroy_Proc) (OvisT_Reception * rcpt_ptr, 
				OvisT_Xmit_Stage stage, void * state_ptr);

typedef void	(*OvisT_Anim_Transmission_Start_Proc) (OvisT_Transmission * xmit_ptr, Packet * source_packet_ptr);
typedef void	(*OvisT_Anim_Transmission_End_Proc) (OvisT_Transmission * xmit_ptr);

typedef void	(*OvisT_Anim_Reception_Start_Proc) (OvisT_Reception * rcpt_ptr);
typedef void	(*OvisT_Anim_Reception_End_Proc) (OvisT_Reception * rcpt_ptr);

typedef struct OvisT_Common_Animation_Callbacks
	{
	OvisT_Anim_Transmitter_Init_Proc		transmitter_init;
	OvisT_Anim_Transmitter_Destroy_Proc		transmitter_destroy;

	OvisT_Anim_Receiver_Init_Proc			receiver_init;
	OvisT_Anim_Receiver_Destroy_Proc		receiver_destroy;
	
	OvisT_Anim_Transmission_Init_Proc		transmission_init;
	OvisT_Anim_Transmission_Destroy_Proc	transmission_destroy;

	OvisT_Anim_Reception_Init_Proc			reception_init;
	OvisT_Anim_Reception_Destroy_Proc		reception_destroy;

	OvisT_Anim_Transmission_Start_Proc		transmission_start;
	OvisT_Anim_Transmission_End_Proc		transmission_end;

	OvisT_Anim_Reception_Start_Proc			reception_start;
	OvisT_Anim_Reception_End_Proc			reception_end;
	
	} OvisT_Common_Animation_Callbacks;

/* Transmission type specific callbacks */

/* Wireless transmissions */
typedef void	(*OvisT_Anim_Wireless_Rxgroup_Pre_Set_Proc) (OvisT_Transmitter * tx_ptr);
typedef void	(*OvisT_Anim_Wireless_Rxgroup_Post_Set_Proc) (OvisT_Transmitter * tx_ptr);
typedef void	(*OvisT_Anim_Wireless_Rxgroup_Increase_Proc) (OvisT_Transmitter * tx_ptr, OvisT_Receiver * rx_ptr);
typedef void	(*OvisT_Anim_Wireless_Rxgroup_Decrease_Proc) (OvisT_Transmitter * tx_ptr, OvisT_Receiver * rx_ptr);
typedef void	(*OvisT_Anim_Wireless_Broadcast_Proc) (OvisT_Transmission * xmit_ptr);

typedef struct OvisT_Wireless_Animation_Callbacks
	{
	OvisT_Common_Animation_Callbacks	common;
	
	/* Wireless animation model specific callbacks */
	struct
		{
		OvisT_Anim_Wireless_Rxgroup_Pre_Set_Proc	rxgroup_pre_set;
		OvisT_Anim_Wireless_Rxgroup_Post_Set_Proc	rxgroup_post_set;
		OvisT_Anim_Wireless_Rxgroup_Increase_Proc	rxgroup_increase;
		OvisT_Anim_Wireless_Rxgroup_Decrease_Proc	rxgroup_decrease;
		OvisT_Anim_Wireless_Broadcast_Proc			broadcast;
		} wireless;
	
	} OvisT_Wireless_Animation_Callbacks;

/* Bus transmissions */
typedef void	(*OvisT_Anim_Bus_Broadcast_Proc) (OvisT_Transmission * xmit_ptr);

typedef struct OvisT_Bus_Animation_Callbacks
	{
	OvisT_Common_Animation_Callbacks	common;

	/* Bus specific callbacks */
	struct
		{
		OvisT_Anim_Bus_Broadcast_Proc	broadcast;
		} bus;
	
	} OvisT_Bus_Animation_Callbacks;

/* Point-to-point link transmissions */
typedef struct OvisT_Ptpt_Link_Animation_Callbacks
	{
	OvisT_Common_Animation_Callbacks	common;

	} OvisT_Ptpt_Link_Animation_Callbacks;


/* Enabling and disabling of client specified animation on particular channel */
SIM_EXPORT OvisT_Transmitter *
Ovis_Wireless_Transmitter_Animation_Enable (Objid ratxch_objid,
	const OvisT_Wireless_Animation_Callbacks * callbacks);

SIM_EXPORT OvisT_Transmitter *
Ovis_Bus_Transmitter_Animation_Enable (Objid butxch_objid,
	const OvisT_Bus_Animation_Callbacks * callbacks);

SIM_EXPORT OvisT_Transmitter *
Ovis_Ptpt_Link_Transmitter_Animation_Enable (Objid pttxch_objid,
	const OvisT_Ptpt_Link_Animation_Callbacks * callbacks);

/* Detaching (stopping animation) */
SIM_EXPORT void
Ovis_Transmitter_Animation_Disable (OvisT_Transmitter * xmit_ptr);


/* Client state access */
SIM_EXPORT void
Ovis_Transmitter_State_Set (OvisT_Transmitter * xmtr_ptr, void * state_ptr);
SIM_EXPORT void *
Ovis_Transmitter_State_Get (OvisT_Transmitter * xmtr_ptr);

SIM_EXPORT void
Ovis_Receiver_State_Set (OvisT_Receiver * rx_ptr, void * state_ptr);
SIM_EXPORT void *
Ovis_Receiver_State_Get (OvisT_Receiver * rx_ptr);

SIM_EXPORT void
Ovis_Transmission_State_Set (OvisT_Transmission * xmit_ptr, void * state_ptr);
SIM_EXPORT void *
Ovis_Transmission_State_Get (OvisT_Transmission * xmit_ptr);

SIM_EXPORT void
Ovis_Reception_State_Set (OvisT_Reception * rcpt_ptr, void * state_ptr);
SIM_EXPORT void *
Ovis_Reception_State_Get (OvisT_Reception * rcpt_ptr);


/* Information access */
SIM_EXPORT OvisT_Entity *
Ovis_Transmitter_Entity_Get (OvisT_Transmitter * xmtr_ptr);

SIM_EXPORT OvisT_Entity *
Ovis_Receiver_Entity_Get (OvisT_Receiver * rcvr_ptr);

SIM_EXPORT Objid
Ovis_Transmitter_Channel_Objid_Get (OvisT_Transmitter * xmtr_ptr);

SIM_EXPORT Objid
Ovis_Receiver_Channel_Objid_Get (OvisT_Receiver * rcvr_ptr);

SIM_EXPORT OvisT_Transmitter *
Ovis_Transmission_Transmitter_Get (OvisT_Transmission * xmit_ptr);

SIM_EXPORT OvisT_Receiver *
Ovis_Reception_Receiver_Get (OvisT_Reception * rcpt_ptr);

SIM_EXPORT OvisT_Transmission *
Ovis_Reception_Transmission_Get (OvisT_Reception * rcpt_ptr);

SIM_EXPORT OpT_uInt32
Ovis_Transmission_Reception_Count (OvisT_Transmission * xmit_ptr);

SIM_EXPORT OvisT_Reception *
Ovis_Transmission_Reception_Nth (OvisT_Transmission * xmit_ptr, unsigned int index);

SIM_EXPORT Packet *
Ovis_Reception_Packet_Get (OvisT_Reception * rcpt_ptr);

SIM_EXPORT OpT_uInt64
Ovis_Transmitter_Id_Get (OvisT_Transmitter * xmtr_ptr);

SIM_EXPORT OpT_uInt64
Ovis_Receiver_Id_Get (OvisT_Receiver * rcvr_ptr);

SIM_EXPORT OpT_uInt64
Ovis_Transmission_Id_Get (OvisT_Transmission * xmit_ptr);

SIM_EXPORT OpT_uInt64
Ovis_Reception_Id_Get (OvisT_Reception * rcpt_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif /* HDR_OVIS_TRANSMISSION_ANIM_H */
