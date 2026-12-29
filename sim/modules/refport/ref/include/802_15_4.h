/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/802_15_4.h (2699 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of 802_15_4_mac, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/****************************************/
/*              Copyright (c) 1987-2008                 */
/*              by OPNET Technologies, Inc.             */
/*              (A Delaware Corporation)                */
/*      7255 Woodmont Av., Suite 250            */
/*     Bethesda, MD 20814, U.S.A.       */
/*                      All Rights Reserved.            */
/****************************************/

#ifndef	_802_15_4_H_INCLUDED_
#define _802_15_4_H_INCLUDED_

/* ZigBee physical layer constants.  */
#define WPANC_EUROPE_BAND_DRATE			20000
#define WPANC_NORTHAMERICA_BAND_DRATE	40000
#define WPANC_WORLDWIDE_BAND_DRATE		250000
#define WPANC_EUROPE_BAND_FREQ			868.3
#define WPANC_NORTHAMERICA_BAND_FREQ	906
#define WPANC_WORLDWIDE_BAND_FREQ		2405
#define WPANC_BANDWIDTH					2

#define WPANC_WORLDWIDE_BAND			1
#define WPANC_NORTHAMERICA_BAND			2
#define WPANC_EUROPE_BAND				3

#define BROADCAST_CODE_ALL          0xffff
#define BROADCAST_CODE_RC           0xfffc

#define WPANC_NWK_FAILURE_CODE 				17
#define WPANC_NWK_JOIN_RESP_FAILURE_CODE 	19
#define WPANC_PARENT_LOST 					18


/* Structure used by the NWK to convey beacon contents to the MAC layer. */
typedef struct
	{
	int pan_id;
	int source_address;
	int router_capacity;
	int end_device_capacity;
	int depth;
	double cap_duration;
	double parent_beacon_offset;
	int max_children;
	int max_routers;
	int max_depth;
	int beacon_order;
	int superframe_order;
	}
	Beacon_Format;

/* Structure used to record neighbor information into the neighbor table. */
/* Initially created by the MAC layer based on beacons received.		  */
typedef struct
	{
	int pan_id;
	int channel;
	int source_address;
	Boolean router_capacity;
	Boolean end_device_capacity;
	int depth;
	double time_received;
	double parent_beacon_offset;
	Boolean potential_parent;
	int max_children;
	int max_routers;
	int max_depth;
	int beacon_order;
	int superframe_order;
	} 
	Neighbor_Entry;

/* Structure used by the NWK to convey addressing  and network info to the MAC. */
typedef struct
	{
	int pan_id;
	int network_address;
	int parent_address;
	int channel;
	int beacon_order;
	int superframe_order;
	}
	Address_Info;
	
/* Channel info structure to be used for each channel that is enabled on a node */
typedef struct
	{
	double 	min_frequency;
	double 	drate;
	int 	tx_band;
	} 
	WPAN_Channel_Info;
	
typedef struct
	{
	Evhandle 	ack_timer_evhandle;
	int			retrans_count;
	Packet*		pkptr;
	int *		key_ptr;
	}
	WPAN_Transmission_Info;
	
typedef struct
	{
	Stathandle* senders_e2e_stathandle;
	}
	WPAN_MAC_Stathandles_Info;
	
typedef struct
	{
	Stathandle *sh1;
	Stathandle *sh2;
	Stathandle *sh3;
	Stathandle *sh4;
	}
	Stathandle_Bundle;
	
	
#endif
