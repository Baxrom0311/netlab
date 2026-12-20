/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ike/isakmp_support.ex.c (60066 bytes, dated 2008-07-30). Not our
 * work. Used under the permission recorded in sim/CONTRACT.md. The only change is this header;
 * the C below is byte-for-byte the reference's.
 *
 * It is compiled as C against sim/modules/refport/include/opnet.h and reaches this product's
 * kernel through the extern "C" shims in sim/modules/refport/src/. The nine kernel procedures it
 * calls are op_prg_pmo_define, op_prg_pmo_alloc, op_prg_list_create, op_prg_list_insert,
 * op_prg_list_access, op_prg_list_remove, op_prg_list_size, op_prg_mem_alloc and
 * op_prg_mem_free, so it is the file that exercises the POOLED-MEMORY family end to end -- the
 * one structural claim in opnet.h that neither of the two files ported before it touched:
 * Pmohandle is a pointer type, a pool defined by op_prg_pmo_define hands out blocks of its
 * element size, and a pooled block may be released with op_prg_mem_free.
 */
/*********************************************************************/
/**																	**/
/** Filename: 		isakmp_support.ex.c								**/
/**																	**/
/** Purpose:		Internal definitions file for all ISAKMP code	**/
/**					and procedures.  ISAKMP is the RFC for IKEv1.	**/
/**					In general, any constructors and functions that	**/
/**					are specific to ISAKMP payloads will be found	**/
/**					in this file.									**/
/**																	**/
/*********************************************************************/

/****************************************/
/* 	     Copyright (c) 2006-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/


#ifndef HDR_ISAKMP_SUPPORT_EX_C
#define HDR_ISAKMP_SUPPORT_EX_C




/**********************/
/***** DIRECTIVES *****/
/**********************/

#include <isakmp_support.h>




EXTERN_C_BEGIN




/****************************/
/***** GLOBAL VARIABLES *****/
/****************************/

/* These variables represent pooled memory handles for all			*/
/* dynamically created ISAKMP data structures.						*/
static Pmohandle 					ISAKMP_Message_Header_Pmh;
static Pmohandle 					ISAKMP_Payload_Header_Pmh;
static Pmohandle 					ISAKMP_SA_Attr_Pmh;
static Pmohandle 					ISAKMP_SA_Attr_Ext_Data_Pmh;
static Pmohandle 					ISAKMP_SA_Payload_Pmh;
static Pmohandle 					ISAKMP_Proposal_Payload_Pmh;
static Pmohandle 					ISAKMP_Transform_Payload_Pmh;
static Pmohandle 					ISAKMP_Key_Exchange_Payload_Pmh;
static Pmohandle 					ISAKMP_ID_Payload_Pmh;
static Pmohandle 					ISAKMP_Hash_Payload_Pmh;
static Pmohandle 					ISAKMP_Nonce_Payload_Pmh;
static Pmohandle 					ISAKMP_Delete_Payload_Pmh;
static Pmohandle 					ISAKMP_Vendor_ID_Payload_Pmh;




/***************************************/
/***** PUBLIC FUNCTION DEFINITIONS *****/
/***************************************/

/** Package Initialization Functions **/

void
isakmp_support_package_init (void)
	
/** This function handles all of the global initializations that	**/
/** are necessary in order for the ISAKMP package to operate.  It	**/
/** will take care of verifying that it is only done once.			**/
	
	{
	static Boolean						Package_Init_Flag = OPC_FALSE;
	
	
	FIN (isakmp_support_package_init (void));
	
	/* If the package has already been initialized, then nothing	*/
	/* needs to be done here.										*/
	if (Package_Init_Flag == OPC_TRUE)
		FOUT;
	
	/* Create the pooled memory globals needed for ISAKMP			*/
	ISAKMP_Message_Header_Pmh = 		op_prg_pmo_define ("ISAKMP Message Header", sizeof (ISAKMP_Message_Header), 128);
	ISAKMP_Payload_Header_Pmh = 		op_prg_pmo_define ("ISAKMP Payload Header", sizeof (ISAKMP_Payload_Header), 128);
	ISAKMP_SA_Attr_Pmh = 				op_prg_pmo_define ("ISAKMP SA Attribute", sizeof (ISAKMP_SA_Attr), 128);
	ISAKMP_SA_Attr_Ext_Data_Pmh = 		op_prg_pmo_define ("ISAKMP SA Attribute Extended", sizeof (ISAKMP_SA_Attr_Ext_Data), 128);
	ISAKMP_SA_Payload_Pmh = 			op_prg_pmo_define ("ISAKMP SA Payload", sizeof (ISAKMP_SA_Payload), 128);
	ISAKMP_Proposal_Payload_Pmh = 		op_prg_pmo_define ("ISAKMP Proposal Payload", sizeof (ISAKMP_Proposal_Payload), 128);
	ISAKMP_Transform_Payload_Pmh = 		op_prg_pmo_define ("ISAKMP Transform Payload", sizeof (ISAKMP_Transform_Payload), 128);
	ISAKMP_Key_Exchange_Payload_Pmh = 	op_prg_pmo_define ("ISAKMP Key Exchange Payload", sizeof (ISAKMP_Key_Exchange_Payload), 128);
	ISAKMP_ID_Payload_Pmh = 			op_prg_pmo_define ("ISAKMP ID Payload", sizeof (ISAKMP_ID_Payload), 128);
	ISAKMP_Hash_Payload_Pmh = 			op_prg_pmo_define ("ISAKMP Hash Payload", sizeof (ISAKMP_Hash_Payload), 128);
	ISAKMP_Nonce_Payload_Pmh = 			op_prg_pmo_define ("ISAKMP Nonce Payload", sizeof (ISAKMP_Nonce_Payload), 128);
	ISAKMP_Delete_Payload_Pmh = 		op_prg_pmo_define ("ISAKMP Delete Payload", sizeof (ISAKMP_Delete_Payload), 128);
	ISAKMP_Vendor_ID_Payload_Pmh = 		op_prg_pmo_define ("ISAKMP Vendor ID Payload", sizeof (ISAKMP_Vendor_ID_Payload), 128);
	
	FOUT;
	}


/** Constructor Functions **/

ISAKMP_Message_Header*
isakmp_support_message_header_create (int initiator_cookie,
									  int responder_cookie,
									  ISAKMP_Payload_Type next_payload,
									  int ike_major_version,
									  int ike_minor_version,
									  int exchange_type,
									  int flags,
									  int message_id)
	
/** This function will allocate memory for a new ISAKMP message		**/
/** header, populate the data members using the information provided**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Message_Header*			message_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_message_header_create (initiator_cookie, responder_cookie, next_payload, ike_major_version,
			ike_minor_version, exchange_type, flags, message_id));
	
	/* Allocate memory for the new data structure.					*/
	message_header_ptr = (ISAKMP_Message_Header *) op_prg_pmo_alloc (ISAKMP_Message_Header_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (message_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	message_header_ptr->initiator_cookie		= initiator_cookie;
	message_header_ptr->responder_cookie		= responder_cookie;
	message_header_ptr->next_payload			= next_payload;
	message_header_ptr->ike_major_version		= ike_major_version;
	message_header_ptr->ike_minor_version		= ike_minor_version;
	message_header_ptr->exchange_type			= exchange_type;
	message_header_ptr->flags					= flags;
	message_header_ptr->message_id				= message_id;
	message_header_ptr->message_length			= 0;
	
	/* Return the newly allocate data structure.					*/
	FRET (message_header_ptr);
	}


ISAKMP_Payload_Header*
isakmp_support_payload_header_create (ISAKMP_Payload_Type next_payload)
	
/** This function will allocate memory for a new ISAKMP payload		**/
/** header, populate the data members using the information provided**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Payload_Header*			payload_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_payload_header_create (next_payload));
	
	/* Allocate memory for the new data structure.					*/
	payload_header_ptr = (ISAKMP_Payload_Header *) op_prg_pmo_alloc (ISAKMP_Payload_Header_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	payload_header_ptr->next_payload			= next_payload;
	payload_header_ptr->reserved				= 0;
	payload_header_ptr->payload_length			= 0;
	
	/* Return the newly allocate data structure.					*/
	FRET (payload_header_ptr);
	}


ISAKMP_SA_Attr*
isakmp_support_sa_attr_create (Boolean af_flag,
							   ISAKMP_SA_Attr_Type attr_type,
							   int value,
							   ISAKMP_SA_Attr_Ext_Data ext_data)
	
/** This function will allocate memory for a new ISAKMP SA attribute**/
/** populate the data members using the information provided and	**/
/** then return the new data structure to the calling function.		**/
	
	{
	ISAKMP_SA_Attr*					sa_attr_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_sa_attr_create (af_flag, attr_type, value, ext_data));
	
	/* Allocate memory for the new data structure.					*/
	sa_attr_ptr = (ISAKMP_SA_Attr *) op_prg_pmo_alloc (ISAKMP_SA_Attr_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (sa_attr_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	sa_attr_ptr->af_flag				= af_flag;
	sa_attr_ptr->type					= attr_type;
	
	/* Based on the provided AF flag, set the value or the extended	*/
	/* data structure in the data union.							*/
	if (af_flag)
		sa_attr_ptr->data.value = value;
	else
		{
		sa_attr_ptr->data.ext_data.length = ext_data.length;
		sa_attr_ptr->data.ext_data.value_ptr = ext_data.value_ptr;
		}
	
	/* Return the newly allocate data structure.					*/
	FRET (sa_attr_ptr);
	}


ISAKMP_SA_Payload*
isakmp_support_sa_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
								  int doi,
								  int situation_size,
								  int situation)
	
/** This function will allocate memory for a new ISAKMP SA payload	**/
/** populate the data members using the information provided		**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_SA_Payload*				sa_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_sa_payload_create (payload_header_ptr, doi, situation_size, situation));
	
	/* Allocate memory for the new data structure.					*/
	sa_payload_ptr = (ISAKMP_SA_Payload *) op_prg_pmo_alloc (ISAKMP_SA_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (sa_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	sa_payload_ptr->payload_header_ptr		= payload_header_ptr;
	sa_payload_ptr->doi						= doi;
	sa_payload_ptr->situation_size			= situation_size;
	sa_payload_ptr->situation				= situation;
	
	/* Return the newly allocate data structure.					*/
	FRET (sa_payload_ptr);
	}


ISAKMP_Proposal_Payload*		
isakmp_support_proposal_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
										int proposal_num,
										int protocol_id,
										int spi_size,
										int spi)
	
/** This function will allocate memory for a new ISAKMP proposal	**/
/** payload,populate the data members using the information provided**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Proposal_Payload*		proposal_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_proposal_payload_create (payload_header_ptr, proposal_num, protocol_id, spi_size, spi));
	
	/* Allocate memory for the new data structure.					*/
	proposal_payload_ptr = (ISAKMP_Proposal_Payload *) op_prg_pmo_alloc (ISAKMP_Proposal_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (proposal_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	proposal_payload_ptr->payload_header_ptr		= payload_header_ptr;
	proposal_payload_ptr->proposal_num				= proposal_num;
	proposal_payload_ptr->protocol_id				= protocol_id;
	proposal_payload_ptr->spi_size					= spi_size;
	proposal_payload_ptr->num_transforms			= 0;
	proposal_payload_ptr->spi						= spi;
	proposal_payload_ptr->total_transform_size		= 0;
	proposal_payload_ptr->transform_payload_lptr	= op_prg_list_create ();
	
	/* Return the newly allocate data structure.					*/
	FRET (proposal_payload_ptr);
	}


ISAKMP_Transform_Payload*		
isakmp_support_transform_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
										 int transform_num,
										 int transform_id)
	
/** This function will allocate memory for a new ISAKMP transform	**/
/** payload,populate the data members using the information provided**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Transform_Payload*		transform_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_transform_payload_create (payload_header_ptr, transform_num, transform_id));
	
	/* Allocate memory for the new data structure.					*/
	transform_payload_ptr = (ISAKMP_Transform_Payload *) op_prg_pmo_alloc (ISAKMP_Transform_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (transform_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	transform_payload_ptr->payload_header_ptr		= payload_header_ptr;
	transform_payload_ptr->transform_num			= transform_num;
	transform_payload_ptr->transform_id				= transform_id;
	transform_payload_ptr->reserved					= 0;
	transform_payload_ptr->total_sa_attr_size		= 0;
	transform_payload_ptr->sa_attributes_lptr		= op_prg_list_create ();
	
	/* Return the newly allocate data structure.					*/
	FRET (transform_payload_ptr);
	}


ISAKMP_Key_Exchange_Payload*	
isakmp_support_key_exchange_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
										 	int key_exchange_data_size,
											void* key_exchange_data_ptr)
	
/** This function will allocate memory for a new ISAKMP key exchange**/
/** payload,populate the data members using the information provided**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Key_Exchange_Payload*	key_exchange_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_key_exchange_payload_create (payload_header_ptr, key_exchange_data_size, key_exchange_data_ptr));
	
	/* Allocate memory for the new data structure.					*/
	key_exchange_payload_ptr = (ISAKMP_Key_Exchange_Payload *) op_prg_pmo_alloc (ISAKMP_Key_Exchange_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (key_exchange_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	key_exchange_payload_ptr->payload_header_ptr		= payload_header_ptr;
	key_exchange_payload_ptr->data_size					= key_exchange_data_size;
	key_exchange_payload_ptr->data_ptr					= key_exchange_data_ptr;
	
	/* Return the newly allocate data structure.					*/
	FRET (key_exchange_payload_ptr);
	}


ISAKMP_ID_Payload*
isakmp_support_id_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
								  int id_type,
								  int doi_data,
								  int id_data_size,
								  void* id_data_ptr)
	
/** This function will allocate memory for a new ISAKMP ID payload	**/
/** populate the data members using the information provided		**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_ID_Payload*				id_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_id_payload_create (payload_header_ptr, id_type, doi_data, id_data_size, id_data_ptr));
	
	/* Allocate memory for the new data structure.					*/
	id_payload_ptr = (ISAKMP_ID_Payload *) op_prg_pmo_alloc (ISAKMP_ID_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (id_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	id_payload_ptr->payload_header_ptr			= payload_header_ptr;
	id_payload_ptr->id_type						= id_type;
	id_payload_ptr->doi_data					= doi_data;
	id_payload_ptr->data_size					= id_data_size;
	id_payload_ptr->data_ptr					= id_data_ptr;
	
	/* Return the newly allocate data structure.					*/
	FRET (id_payload_ptr);
	}


ISAKMP_Hash_Payload*
isakmp_support_hash_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
									int hash_data_size,
									void* hash_data_ptr)
	
/** This function will allocate memory for a new ISAKMP Hash payload**/
/** populate the data members using the information provided		**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Hash_Payload*			hash_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_hash_payload_create (payload_header_ptr, hash_data_size, hash_data_ptr));
	
	/* Allocate memory for the new data structure.					*/
	hash_payload_ptr = (ISAKMP_Hash_Payload *) op_prg_pmo_alloc (ISAKMP_Hash_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (hash_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	hash_payload_ptr->payload_header_ptr		= payload_header_ptr;
	hash_payload_ptr->data_size					= hash_data_size;
	hash_payload_ptr->data_ptr					= hash_data_ptr;
	
	/* Return the newly allocate data structure.					*/
	FRET (hash_payload_ptr);
	}


ISAKMP_Nonce_Payload*
isakmp_support_nonce_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
									 int nonce_data_size,
									 void* nonce_data_ptr)
	
/** This function will allocate memory for a new ISAKMP Nonce		**/
/** payload,populate the data members using the information provided**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Nonce_Payload*			nonce_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_nonce_payload_create (payload_header_ptr, nonce_data_size, nonce_data_ptr));
	
	/* Allocate memory for the new data structure.					*/
	nonce_payload_ptr = (ISAKMP_Nonce_Payload *) op_prg_pmo_alloc (ISAKMP_Nonce_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (nonce_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	nonce_payload_ptr->payload_header_ptr		= payload_header_ptr;
	nonce_payload_ptr->data_size				= nonce_data_size;
	nonce_payload_ptr->data_ptr					= nonce_data_ptr;
	
	/* Return the newly allocate data structure.					*/
	FRET (nonce_payload_ptr);
	}


ISAKMP_Delete_Payload*
isakmp_support_delete_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
									  int doi,
									  int protocol_id,
									  int spi_size)
	
/** This function will allocate memory for a new ISAKMP Delete		**/
/** payload,populate the data members using the information provided**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Delete_Payload*			delete_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_delete_payload_create (payload_header_ptr, doi, protocol_id, spi_size));
	
	/* Allocate memory for the new data structure.					*/
	delete_payload_ptr = (ISAKMP_Delete_Payload *) op_prg_pmo_alloc (ISAKMP_Delete_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (delete_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	delete_payload_ptr->payload_header_ptr		= payload_header_ptr;
	delete_payload_ptr->doi						= doi;
	delete_payload_ptr->protocol_id				= protocol_id;
	delete_payload_ptr->spi_size				= spi_size;
	delete_payload_ptr->num_spi					= 0;
	delete_payload_ptr->spi_lptr				= op_prg_list_create ();
	
	/* Return the newly allocate data structure.					*/
	FRET (delete_payload_ptr);
	}


ISAKMP_Vendor_ID_Payload*
isakmp_support_vendor_id_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
										 int vendor_id_size,
										 void* vendor_id_ptr)
	
/** This function will allocate memory for a new ISAKMP Vendor ID	**/
/** payload,populate the data members using the information provided**/
/** and then return the new data structure to the calling function.	**/
	
	{
	ISAKMP_Vendor_ID_Payload*		vendor_id_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_vendor_id_payload_create (payload_header_ptr, vendor_id_size, vendor_id_ptr));
	
	/* Allocate memory for the new data structure.					*/
	vendor_id_payload_ptr = (ISAKMP_Vendor_ID_Payload *) op_prg_pmo_alloc (ISAKMP_Vendor_ID_Payload_Pmh);
	
	/* Verify that the memory was allocated.  If not, return NIL.	*/
	if (vendor_id_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set all data structure data members.							*/
	vendor_id_payload_ptr->payload_header_ptr		= payload_header_ptr;
	vendor_id_payload_ptr->vendor_id_size			= vendor_id_size;
	vendor_id_payload_ptr->vendor_id_ptr			= vendor_id_ptr;
	
	/* Return the newly allocate data structure.					*/
	FRET (vendor_id_payload_ptr);
	}


/** Destructor Functions **/

void
isakmp_support_message_header_destroy (ISAKMP_Message_Header* message_header_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP message header.									**/
	
	{
	FIN (isakmp_support_message_header_destroy (message_header_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (message_header_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (message_header_ptr);
	
	FOUT;
	}


void
isakmp_support_payload_header_destroy (ISAKMP_Payload_Header* payload_header_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP payload header.									**/
	
	{
	FIN (isakmp_support_payload_header_destroy (payload_header_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (payload_header_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (payload_header_ptr);
	
	FOUT;
	}


void
isakmp_support_sa_attr_destroy (ISAKMP_SA_Attr* sa_attr_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP SA attribute.									**/
/** NOTE: If an extended attribute was used, then it is the user's	**/
/** responsibility to deallocate any memory associated with the		**/
/** value_ptr data member in the extended attribute.  This function	**/
/** will not attempt to deallocate any memory stored using that		**/
/** data member.													**/
	
	{
	FIN (isakmp_support_sa_attr_destroy (sa_attr_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (sa_attr_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (sa_attr_ptr);
	
	FOUT;
	}


void
isakmp_support_sa_payload_destroy (ISAKMP_SA_Payload* sa_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP SA payload.										**/
	
	{
	FIN (isakmp_support_sa_payload_destroy (sa_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (sa_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (sa_payload_ptr->payload_header_ptr);
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (sa_payload_ptr);
	
	FOUT;
	}


void
isakmp_support_proposal_payload_destroy (ISAKMP_Proposal_Payload* proposal_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP Proposal payload.								**/
	
	{
	FIN (isakmp_support_proposal_payload_destroy (proposal_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (proposal_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (proposal_payload_ptr->payload_header_ptr);
	
	/* Deallocate the dynamically created list of Transform paylaods*/
	/* if it exists.												*/
	if (proposal_payload_ptr->transform_payload_lptr)
		{
		/* Empty the list of Transform payloads if there are any	*/
		/* left.													*/
		while (op_prg_list_size (proposal_payload_ptr->transform_payload_lptr) > 0)
			isakmp_support_transform_payload_destroy ((ISAKMP_Transform_Payload *) op_prg_list_remove (proposal_payload_ptr->transform_payload_lptr, OPC_LISTPOS_HEAD));
		
		prg_mem_free (proposal_payload_ptr->transform_payload_lptr);
		}
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (proposal_payload_ptr);
	
	FOUT;
	}


void
isakmp_support_transform_payload_destroy (ISAKMP_Transform_Payload* transform_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP Transform payload.								**/
	
	{
	FIN (isakmp_support_transform_payload_destroy (transform_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (transform_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (transform_payload_ptr->payload_header_ptr);
	
	/* Deallocate the dynamically created list of SA attributes if	*/
	/* it exists.													*/
	if (transform_payload_ptr->sa_attributes_lptr)
		{
		/* Empty the list of SA attributes if there are any left.	*/
		while (op_prg_list_size (transform_payload_ptr->sa_attributes_lptr) > 0)
			isakmp_support_sa_attr_destroy ((ISAKMP_SA_Attr *) op_prg_list_remove (transform_payload_ptr->sa_attributes_lptr, OPC_LISTPOS_HEAD));
		
		prg_mem_free (transform_payload_ptr->sa_attributes_lptr);
		}
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (transform_payload_ptr);
	
	FOUT;
	}


void
isakmp_support_key_exchange_payload_destroy (ISAKMP_Key_Exchange_Payload* key_exchange_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP Key Exchange payload.							**/
/** NOTE: If anything was stored using the data_ptr data member for	**/
/** this data structure, it is user's responsibility to deallocate	**/
/** that memory before calling this function.  This function will	**/
/** not attempt to deallocate any memory stored using that member.	**/
	
	{
	FIN (isakmp_support_key_exchange_payload_destroy (key_exchange_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (key_exchange_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (key_exchange_payload_ptr->payload_header_ptr);
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (key_exchange_payload_ptr);
	
	FOUT;
	}


void
isakmp_support_id_payload_destroy (ISAKMP_ID_Payload* id_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP ID payload.										**/
/** NOTE: If anything was stored using the data_ptr data member for	**/
/** this data structure, it is user's responsibility to deallocate	**/
/** that memory before calling this function.  This function will	**/
/** not attempt to deallocate any memory stored using that member.	**/
	
	{
	FIN (isakmp_support_id_payload_destroy (id_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (id_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (id_payload_ptr->payload_header_ptr);
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (id_payload_ptr);
	
	FOUT;
	}


void
isakmp_support_hash_payload_destroy (ISAKMP_Hash_Payload* hash_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP Hash payload.									**/
/** NOTE: If anything was stored using the data_ptr data member for	**/
/** this data structure, it is user's responsibility to deallocate	**/
/** that memory before calling this function.  This function will	**/
/** not attempt to deallocate any memory stored using that member.	**/
	
	{
	FIN (isakmp_support_hash_payload_destroy (hash_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (hash_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (hash_payload_ptr->payload_header_ptr);
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (hash_payload_ptr);
	
	FOUT;
	}


void
isakmp_support_nonce_payload_destroy (ISAKMP_Nonce_Payload* nonce_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP Nonce payload.									**/
/** NOTE: If anything was stored using the data_ptr data member for	**/
/** this data structure, it is user's responsibility to deallocate	**/
/** that memory before calling this function.  This function will	**/
/** not attempt to deallocate any memory stored using that member.	**/
	
	{
	FIN (isakmp_support_nonce_payload_destroy (nonce_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (nonce_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (nonce_payload_ptr->payload_header_ptr);
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (nonce_payload_ptr);
	
	FOUT;
	}


void
isakmp_support_delete_payload_destroy (ISAKMP_Delete_Payload* delete_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP Delete payload.									**/
	
	{
	FIN (isakmp_support_delete_payload_destroy (delete_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (delete_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (delete_payload_ptr->payload_header_ptr);
	
	/* Deallocate the dynamically created list of SPIs if it exists.*/
	if (delete_payload_ptr->spi_lptr)
		{
		/* Empty the list of SPIs if there are any left.			*/
		while (op_prg_list_size (delete_payload_ptr->spi_lptr) > 0)
			op_prg_mem_free ((int *) op_prg_list_remove (delete_payload_ptr->spi_lptr, OPC_LISTPOS_HEAD));
		
		prg_mem_free (delete_payload_ptr->spi_lptr);
		}
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (delete_payload_ptr);
	
	FOUT;
	}


void
isakmp_support_vendor_id_payload_destroy (ISAKMP_Vendor_ID_Payload* vendor_id_payload_ptr)
	
/** This function will deallocate memory associated with the		**/
/** provided ISAKMP Vendor ID payload.								**/
/** NOTE: If anything was stored using the vendor_id_ptr member for	**/
/** this data structure, it is user's responsibility to deallocate	**/
/** that memory before calling this function.  This function will	**/
/** not attempt to deallocate any memory stored using that member.	**/
	
	{
	FIN (isakmp_support_vendor_id_payload_destroy (vendor_id_payload_ptr));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (vendor_id_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Free the memory for the payload header.						*/
	isakmp_support_payload_header_destroy (vendor_id_payload_ptr->payload_header_ptr);
	
	/* Free the memory associated with the data structure.			*/
	op_prg_mem_free (vendor_id_payload_ptr);
	
	FOUT;
	}


/** Copy Functions **/

ISAKMP_Message_Header*			
isakmp_support_message_header_copy (ISAKMP_Message_Header* message_header_ptr,
									int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP message		**/
/** header, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Message_Header*			copy_message_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_message_header_copy (message_header_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (message_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_message_header_ptr = isakmp_support_message_header_create (message_header_ptr->initiator_cookie,
																	message_header_ptr->responder_cookie,
																	message_header_ptr->next_payload,
																	message_header_ptr->ike_major_version,
																	message_header_ptr->ike_minor_version,
																	message_header_ptr->exchange_type,
																	message_header_ptr->flags,
																	message_header_ptr->message_id);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_message_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Finally, copy over any other data members that weren't set	*/
	/* by creating the data structure.								*/
	copy_message_header_ptr->message_length = message_header_ptr->message_length;
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_message_header_ptr);
	}


ISAKMP_Payload_Header*
isakmp_support_payload_header_copy (ISAKMP_Payload_Header* payload_header_ptr,
									int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP payload		**/
/** header, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_payload_header_copy (payload_header_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_payload_header_ptr = isakmp_support_payload_header_create (payload_header_ptr->next_payload);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Finally, copy over any other data members that weren't set	*/
	/* by creating the data structure.								*/
	copy_payload_header_ptr->payload_length = payload_header_ptr->payload_length;
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_payload_header_ptr);
	}


ISAKMP_SA_Attr*
isakmp_support_sa_attr_copy (ISAKMP_SA_Attr* sa_attr_ptr,
							 int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP SA			**/
/** attribute, populate the data members using the original data	**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_SA_Attr*					copy_sa_attr_ptr = OPC_NIL;
	int								dummy_value;
	ISAKMP_SA_Attr_Ext_Data			dummy_ext_data;
	
	
	FIN (isakmp_support_sa_attr_copy (sa_attr_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (sa_attr_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Set dummy variables to remove compilation warnings.			*/
	dummy_value = 0;
	dummy_ext_data.length = 0;
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	if (sa_attr_ptr->af_flag)
		copy_sa_attr_ptr = isakmp_support_sa_attr_create (sa_attr_ptr->af_flag,
														  sa_attr_ptr->type,
														  sa_attr_ptr->data.value,
														  dummy_ext_data);
	else
		copy_sa_attr_ptr = isakmp_support_sa_attr_create (sa_attr_ptr->af_flag,
														  sa_attr_ptr->type,
														  dummy_value,
														  sa_attr_ptr->data.ext_data);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_sa_attr_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_sa_attr_ptr);
	}


ISAKMP_SA_Payload*
isakmp_support_sa_payload_copy (ISAKMP_SA_Payload* sa_payload_ptr,
								int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP SA			**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_SA_Payload*				copy_sa_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_sa_payload_copy (sa_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (sa_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (sa_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_sa_payload_ptr = isakmp_support_sa_payload_create (copy_payload_header_ptr,
															sa_payload_ptr->doi,
															sa_payload_ptr->situation_size,
															sa_payload_ptr->situation);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_sa_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_sa_payload_ptr);
	}


ISAKMP_Proposal_Payload*
isakmp_support_proposal_payload_copy (ISAKMP_Proposal_Payload* proposal_payload_ptr,
									  int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP Proposal	**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Proposal_Payload*		copy_proposal_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	ISAKMP_Transform_Payload*		copy_transform_payload_ptr = OPC_NIL;
	int								i;
	
	
	FIN (isakmp_support_proposal_payload_copy (proposal_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (proposal_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (proposal_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_proposal_payload_ptr = isakmp_support_proposal_payload_create (copy_payload_header_ptr,
																		proposal_payload_ptr->proposal_num,
																		proposal_payload_ptr->protocol_id,
																		proposal_payload_ptr->spi_size,
																		proposal_payload_ptr->spi);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_proposal_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Finally, copy over any other data members that weren't set	*/
	/* by creating the data structure.								*/
	copy_proposal_payload_ptr->num_transforms 		= proposal_payload_ptr->num_transforms;
	copy_proposal_payload_ptr->total_transform_size	= proposal_payload_ptr->total_transform_size;
	
	/* Loop through each of the transform payloads in the list and	*/
	/* create a copy of them for the new structure.					*/
	for (i = 0; i < op_prg_list_size (proposal_payload_ptr->transform_payload_lptr); i++)
		{
		/* Create the copy of the current transform payload.		*/
		copy_transform_payload_ptr = isakmp_support_transform_payload_copy
			((ISAKMP_Transform_Payload *) op_prg_list_access (proposal_payload_ptr->transform_payload_lptr, i), 0);
		
		/* Add the copy to the list of transform payloads.			*/
		op_prg_list_insert (copy_proposal_payload_ptr->transform_payload_lptr, copy_transform_payload_ptr, OPC_LISTPOS_TAIL);
		}
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_proposal_payload_ptr);
	}


ISAKMP_Transform_Payload*
isakmp_support_transform_payload_copy (ISAKMP_Transform_Payload* transform_payload_ptr,
									   int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP Transform	**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Transform_Payload*		copy_transform_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	ISAKMP_SA_Attr*					copy_sa_attr_ptr = OPC_NIL;
	int								i;
	
	
	FIN (isakmp_support_transform_payload_copy (transform_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (transform_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (transform_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_transform_payload_ptr = isakmp_support_transform_payload_create (copy_payload_header_ptr,
																		  transform_payload_ptr->transform_num,
																		  transform_payload_ptr->transform_id);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_transform_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Finally, copy over any other data members that weren't set	*/
	/* by creating the data structure.								*/
	copy_transform_payload_ptr->total_sa_attr_size = transform_payload_ptr->total_sa_attr_size;
	
	/* Loop through each of the SA attributes in the list and		*/
	/* create a copy of them for the new structure.					*/
	for (i = 0; i < op_prg_list_size (transform_payload_ptr->sa_attributes_lptr); i++)
		{
		/* Create the copy of the current transform payload.		*/
		copy_sa_attr_ptr = isakmp_support_sa_attr_copy
			((ISAKMP_SA_Attr *) op_prg_list_access (transform_payload_ptr->sa_attributes_lptr, i), 0);
		
		/* Add the copy to the list of transform payloads.			*/
		op_prg_list_insert (copy_transform_payload_ptr->sa_attributes_lptr, copy_sa_attr_ptr, OPC_LISTPOS_TAIL);
		}
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_transform_payload_ptr);
	}


ISAKMP_Key_Exchange_Payload*
isakmp_support_key_exchange_payload_copy (ISAKMP_Key_Exchange_Payload* key_exchange_payload_ptr,
										  int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP Key Exchange**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Key_Exchange_Payload*	copy_key_exchange_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_key_exchange_payload_copy (key_exchange_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (key_exchange_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (key_exchange_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_key_exchange_payload_ptr = isakmp_support_key_exchange_payload_create (copy_payload_header_ptr,
																				key_exchange_payload_ptr->data_size,
																				key_exchange_payload_ptr->data_ptr);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_key_exchange_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_key_exchange_payload_ptr);
	}


ISAKMP_ID_Payload*
isakmp_support_id_payload_copy (ISAKMP_ID_Payload* id_payload_ptr,
							 	int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP ID			**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_ID_Payload*				copy_id_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_id_payload_copy (id_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (id_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (id_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_id_payload_ptr = isakmp_support_id_payload_create (copy_payload_header_ptr,
															id_payload_ptr->id_type,
															id_payload_ptr->doi_data,
															id_payload_ptr->data_size,
															id_payload_ptr->data_ptr);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_id_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_id_payload_ptr);
	}


ISAKMP_Hash_Payload*
isakmp_support_hash_payload_copy (ISAKMP_Hash_Payload* hash_payload_ptr,
								  int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP Hash		**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Hash_Payload*			copy_hash_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_hash_payload_copy (hash_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (hash_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (hash_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_hash_payload_ptr = isakmp_support_hash_payload_create (copy_payload_header_ptr,
																hash_payload_ptr->data_size,
																hash_payload_ptr->data_ptr);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_hash_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_hash_payload_ptr);
	}


ISAKMP_Nonce_Payload*
isakmp_support_nonce_payload_copy (ISAKMP_Nonce_Payload* nonce_payload_ptr,
								   int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP Nonce		**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Nonce_Payload*			copy_nonce_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_nonce_payload_copy (nonce_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (nonce_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (nonce_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_nonce_payload_ptr = isakmp_support_nonce_payload_create (copy_payload_header_ptr,
																  nonce_payload_ptr->data_size,
																  nonce_payload_ptr->data_ptr);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_nonce_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_nonce_payload_ptr);
	}


ISAKMP_Delete_Payload*
isakmp_support_delete_payload_copy (ISAKMP_Delete_Payload* delete_payload_ptr,
									int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP Delete		**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Delete_Payload*			copy_delete_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	int*							copy_spi_ptr = OPC_NIL;
	int								i;
	
	
	FIN (isakmp_support_delete_payload_copy (delete_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (delete_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (delete_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_delete_payload_ptr = isakmp_support_delete_payload_create (copy_payload_header_ptr,
																	delete_payload_ptr->doi,
																	delete_payload_ptr->protocol_id,
																	delete_payload_ptr->spi_size);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_delete_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Finally, copy over any other data members that weren't set	*/
	/* by creating the data structure.								*/
	copy_delete_payload_ptr->num_spi = delete_payload_ptr->num_spi;
	
	/* Loop through each of the SA attributes in the list and		*/
	/* create a copy of them for the new structure.					*/
	for (i = 0; i < op_prg_list_size (delete_payload_ptr->spi_lptr); i++)
		{
		/* Create the copy of the current transform payload.		*/
		copy_spi_ptr = (int *) op_prg_mem_alloc (sizeof (int));
		*copy_spi_ptr = *((int *) op_prg_list_access (delete_payload_ptr->spi_lptr, i));
		
		/* Add the copy to the list of transform payloads.			*/
		op_prg_list_insert (copy_delete_payload_ptr->spi_lptr, copy_spi_ptr, OPC_LISTPOS_TAIL);
		}
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_delete_payload_ptr);
	}


ISAKMP_Vendor_ID_Payload*
isakmp_support_vendor_id_payload_copy (ISAKMP_Vendor_ID_Payload* vendor_id_payload_ptr,
									   int PRG_ARG_UNUSED (alloc_size))
	
/** This function will allocate memory for a new ISAKMP Vendor ID	**/
/** payload, populate the data members using the original data		**/
/** structure provided and then return the new copied data structure**/
/** to the calling function.										**/
	
	{
	ISAKMP_Vendor_ID_Payload*		copy_vendor_id_payload_ptr = OPC_NIL;
	ISAKMP_Payload_Header*			copy_payload_header_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_vendor_id_payload_copy (vendor_id_payload_ptr, alloc_size));
	
	/* Verify that the provided pointer is not NULL.				*/
	if (vendor_id_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new payload header for the data structure copy.		*/
	copy_payload_header_ptr = isakmp_support_payload_header_copy (vendor_id_payload_ptr->payload_header_ptr, 0);
	
	/* Verify that the new payload header was properly allocated.	*/
	if (copy_payload_header_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create a new data structure that will be the copy returned	*/
	/* to the calling function.										*/
	copy_vendor_id_payload_ptr = isakmp_support_vendor_id_payload_create (copy_payload_header_ptr,
																		  vendor_id_payload_ptr->vendor_id_size,
																		  vendor_id_payload_ptr->vendor_id_ptr);
	
	/* Verify that the newly allocated structure exists.			*/
	if (copy_vendor_id_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Return the newly allocate data structure.					*/
	FRET (copy_vendor_id_payload_ptr);
	}


/** Modifier Functions **/

void
isakmp_support_proposal_payload_add_transform (ISAKMP_Proposal_Payload* proposal_payload_ptr,
											   ISAKMP_Transform_Payload* transform_payload_ptr)
	
/** This function will add the provided Transform payload to the	**/
/** list of transforms associated with the provided Proposal		**/
/** payload.  Any data members on the proposal payload that are		**/
/** based on the number of transform payloads will also be updated.	**/
/** Transform payloads will be added to the end of the list, so		**/
/** they need to be added in the order in which they are preferred.	**/
	
	{
	FIN (isakmp_support_proposal_payload_add_transform (proposal_payload_ptr, transform_payload_ptr));
	
	/* Make sure that both of the provided data structures are not	*/
	/* NULL before continuing.										*/
	if ((proposal_payload_ptr == OPC_NIL) || (transform_payload_ptr == OPC_NIL))
		FOUT;
	
	/* Add the transform payload to the list of transform paylaods	*/
	/* on the proposal payload.										*/
	op_prg_list_insert (proposal_payload_ptr->transform_payload_lptr, transform_payload_ptr, OPC_LISTPOS_TAIL);
	
	/* Update the number of transforms data member.					*/
	proposal_payload_ptr->num_transforms++;
	
	/* Finally, update the total size of all transform payloads as	*/
	/* seen by this proposal payload.								*/
	proposal_payload_ptr->total_transform_size = proposal_payload_ptr->total_transform_size +
		isakmp_support_transform_payload_size_bytes (transform_payload_ptr);
	
	FOUT;
	}


ISAKMP_Transform_Payload*
isakmp_support_proposal_payload_remove_transform (ISAKMP_Proposal_Payload* proposal_payload_ptr)
	
/** This function will remove the most preferred Transform payload	**/
/** from the list of transforms contained within the provided		**/
/** Proposal payload.  Any data members on the proposal payload that**/
/** are based on the number of transform payloads will also be		**/
/** updated.  If there are no more Transform payloads found in the	**/
/** list associated with the provided Proposal payload, then NIL	**/
/** will be returned.												**/
	
	{
	ISAKMP_Transform_Payload*		transform_payload_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_proposal_payload_remove_transform (proposal_payload_ptr));
	
	/* Verify that the provided proposal payload is not NULL.		*/
	if ((proposal_payload_ptr == OPC_NIL) ||
		(proposal_payload_ptr->transform_payload_lptr == OPC_NIL) ||
		(op_prg_list_size (proposal_payload_ptr->transform_payload_lptr) == 0))
		FRET (OPC_NIL);
	
	/* Remove the transform payload from the top of the list.		*/
	transform_payload_ptr = (ISAKMP_Transform_Payload *) op_prg_list_remove (proposal_payload_ptr->transform_payload_lptr, OPC_LISTPOS_HEAD);
	
	/* Verify that the removed transform exists.					*/
	if (transform_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Update the number of transforms data member, and the size of	*/
	/* the transform payloads as seen by the proposal payload.		*/
	proposal_payload_ptr->num_transforms--;
	proposal_payload_ptr->total_transform_size = proposal_payload_ptr->total_transform_size - 
		isakmp_support_transform_payload_size_bytes (transform_payload_ptr);
	
	/* Return the removed transform payload.						*/
	FRET (transform_payload_ptr);
	}


void
isakmp_support_transform_payload_add_sa_attr (ISAKMP_Transform_Payload* transform_payload_ptr,
											  ISAKMP_SA_Attr* sa_attr_ptr)
	
/** This function will add the provided SA attribute to the	list	**/
/** of attributes associated with the provided Transform			**/
/** payload.  Any data members on the SA payload that are based		**/
/** on the number of SA attributes will also be updated.			**/
	
	{
	FIN (isakmp_support_transform_payload_add_sa_attr (transform_payload_ptr, sa_attr_ptr));
	
	/* Verify that both data structures provided exist.				*/
	if ((transform_payload_ptr == OPC_NIL) || (sa_attr_ptr == OPC_NIL))
		FOUT;
	
	/* Add the SA attributes to the list on the transform payload.	*/
	op_prg_list_insert (transform_payload_ptr->sa_attributes_lptr, sa_attr_ptr, OPC_LISTPOS_TAIL);
	
	/* Finally, update the total size of all security association	*/
	/* attributes as seen by this transfomr payload.				*/
	transform_payload_ptr->total_sa_attr_size = transform_payload_ptr->total_sa_attr_size +
		isakmp_support_sa_attr_size_bytes (sa_attr_ptr);
	
	FOUT;
	}


ISAKMP_SA_Attr*
isakmp_support_transform_payload_remove_sa_attr (ISAKMP_Transform_Payload* transform_payload_ptr)
	
/** This function will remove the next SA attribute from the list	**/
/** of attributes contained within the provided Transform payload.	**/
/** Any data members on the Transform payload that are based on the	**/
/** number of SA attributes will also be updated.  If there are no	**/
/** more SA attributes found in the list associated with the		**/
/** provided Transform payload, then NIL will be returned.			**/
	
	{
	ISAKMP_SA_Attr*					sa_attr_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_transform_payload_remove_sa_attr (transform_payload_ptr));
	
	/* Verify that the provided transform payload is not NULL.		*/
	if (transform_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Remove the security association attribute from the top of	*/
	/* the list.													*/
	sa_attr_ptr = (ISAKMP_SA_Attr *) op_prg_list_remove (transform_payload_ptr->sa_attributes_lptr, OPC_LISTPOS_HEAD);
	
	/* Verify that the removed SA attribute exists.					*/
	if (sa_attr_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Update the size of the security association attributes as	*/
	/* seen by the transform payload.								*/
	transform_payload_ptr->total_sa_attr_size = transform_payload_ptr->total_sa_attr_size - 
		isakmp_support_sa_attr_size_bytes (sa_attr_ptr);
	
	/* Return the removed SA attribute.								*/
	FRET (sa_attr_ptr);
	}


int
isakmp_support_transform_payload_num_sa_attr (ISAKMP_Transform_Payload* transform_payload_ptr)
	
/** This function will return the number of SA attributes that are	**/
/** set in the provided transform payload.							**/
	
	{
	FIN (isakmp_support_transform_payload_num_sa_attr (transform_payload_ptr));
	
	/* Verify that the provided transform payload is not NULL.		*/
	if (transform_payload_ptr == OPC_NIL)
		FRET (0);
	
	/* Return the number of SA attributes found in the payload.		*/
	FRET (op_prg_list_size (transform_payload_ptr->sa_attributes_lptr));
	}


ISAKMP_SA_Attr*
isakmp_support_transform_payload_access_sa_attr (ISAKMP_Transform_Payload* transform_payload_ptr,
												 int sa_attr_index)
	
/** This function will access SA attributes from the list of		**/
/** attributes contained within the provided Transform payload.		**/
/** If the provided position is invalid, then NIL will be returned.	**/
	
	{
	ISAKMP_SA_Attr*					sa_attr_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_transform_payload_remove_sa_attr (transform_payload_ptr));
	
	/* Verify that the provided transform payload is not NULL.		*/
	if (transform_payload_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Verify that the provided position is valid.					*/
	if (sa_attr_index >= isakmp_support_transform_payload_num_sa_attr (transform_payload_ptr))
		FRET (OPC_NIL);
	
	/* Access the security association attribute from the top of	*/
	/* the list.													*/
	sa_attr_ptr = (ISAKMP_SA_Attr *) op_prg_list_access (transform_payload_ptr->sa_attributes_lptr, sa_attr_index);
	
	/* Return the accessed SA attribute.							*/
	FRET (sa_attr_ptr);
	}


void
isakmp_support_delete_payload_add_spi (ISAKMP_Delete_Payload* delete_payload_ptr,
									   int spi)
	
/** This function will add the provided SPI to the list of SPIs		**/
/** associated with the provided Delete payload.  Any data members	**/
/** that are based on the number of SPIs will also be updated.		**/
	
	{
	int*							spi_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_delete_payload_add_spi (delete_payload_ptr, spi));
	
	/* Verify that the Delete payload provided exists.				*/
	if (delete_payload_ptr == OPC_NIL)
		FOUT;
	
	/* Allocate memory for a new integer pointer structure and		*/
	/* store the contents of the provided SPI in it.				*/
	spi_ptr = (int *) op_prg_mem_alloc (sizeof (int));
	*spi_ptr = spi;
	
	/* Add the SPI pointer to the list on the delete payload.		*/
	op_prg_list_insert (delete_payload_ptr->spi_lptr, spi_ptr, OPC_LISTPOS_TAIL);
	
	/* Update the number of SPIs data member.						*/
	delete_payload_ptr->num_spi++;
	
	FOUT;
	}


int
isakmp_support_delete_payload_remove_spi (ISAKMP_Delete_Payload* delete_payload_ptr)
	
/** This function will remove the next SPI from the list of SPIs	**/
/** contained within the provided Delete payload.  Any data members	**/
/** on the Delete payload that are based on the number of SPIs will	**/
/** also be updated.  If there are no more SPIs found in the list,	**/
/** then a value of INVALID will be returned.						**/
	
	{
	int*							spi_ptr = OPC_NIL;
	
	
	FIN (isakmp_support_delete_payload_remove_spi (delete_payload_ptr));
	
	/* Verify that the Delete payload provided exists.				*/
	if (delete_payload_ptr == OPC_NIL)
		FRET (ISAKMP_SPI_INVALID);
	
	/* Make sure there is at least one SPI in the list.				*/
	if (op_prg_list_size (delete_payload_ptr->spi_lptr) == 0)
		FRET (ISAKMP_SPI_INVALID);
	
	/* Remove the SPI from the top of the list.						*/
	spi_ptr = (int *) op_prg_list_remove (delete_payload_ptr->spi_lptr, OPC_LISTPOS_HEAD);
	
	/* Verify that the removed SPI pointer exists.					*/
	if (spi_ptr == OPC_NIL)
		FRET (ISAKMP_SPI_INVALID);
	
	/* Update the number of SPIs data member.						*/
	delete_payload_ptr->num_spi--;
	
	/* Return the removed SA attribute.								*/
	FRET (*spi_ptr);
	}




EXTERN_C_END




#endif /* HDR_ISAKMP_SUPPORT_EX_C */
