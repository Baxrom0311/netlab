/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/isakmp_support.h (29836 bytes, dated 2008-01-21). Not our
 * work. Used under the permission recorded in sim/CONTRACT.md. The only change is this header.
 * It compiles here against sim/modules/refport/include/opnet.h, which is OURS (reconstructed),
 * and takes List, Pmohandle and Boolean from there.
 */
/*********************************************************************/
/**																	**/
/** Filename: 		isakmp_support.h								**/
/**																	**/
/** Purpose:		Internal definitions file for all ISAKMP code	**/
/**					and procedures.  ISAKMP is the RFC for IKEv1.	**/
/**					In general, any constructors and functions that	**/
/**					are specific to ISAKMP payloads will be found	**/
/**					in this file.									**/
/**																	**/
/*********************************************************************/

/*********************************************************************/
/** 																**/
/** "HAIPE" and the "HAIPE" design are trademarks of the National	**/
/** Security Agency, an agency of the United States Government and	**/
/** used with permission.											**/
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


#ifndef HDR_ISAKMP_SUPPORT_H
#define HDR_ISAKMP_SUPPORT_H




/**********************/
/***** DIRECTIVES *****/
/**********************/

#include <opnet.h>




EXTERN_C_BEGIN




/*********************/
/***** CONSTANTS *****/
/*********************/

/* Default values for SA attributes.								*/
#define ISAKMP_SA_ATTR_VALUE_INVALID						-1

/* Invalid configuration for SPIs.									*/
#define ISAKMP_SPI_INVALID									-1

/* These constants define the fixed sizes of the headers that are	*/
/* found in ISAKMP messages.										*/
#define ISAKMP_MESSAGE_HEADER_SIZE_BYTES					28
#define ISAKMP_PAYLOAD_HEADER_SIZE_BYTES					4

/* These constants define the size of the fixed portions of each	*/
/* payload.  Within a payload, there are fields that are fixed, and	*/
/* potentially some that are variable size.  These constants define	*/
/* the fixed portion, and will be used by the payload size MACROS	*/
/* that will be defined in this file.								*/
#define ISAKMP_SA_ATTR_FIXED_SIZE_BYTES						4
#define ISAKMP_SA_PAYLOAD_FIXED_SIZE_BYTES					(4 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define ISAKMP_PROPOSAL_PAYLOAD_FIXED_SIZE_BYTES			(4 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define ISAKMP_TRANSFORM_PAYLOAD_FIXED_SIZE_BYTES			(4 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define ISAKMP_KEY_EXCHANGE_PAYLOAD_FIXED_SIZE_BYTES		(0 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define ISAKMP_ID_PAYLOAD_FIXED_SIZE_BYTES					(4 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define ISAKMP_HASH_PAYLOAD_FIXED_SIZE_BYTES				(0 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define ISAKMP_NONCE_PAYLOAD_FIXED_SIZE_BYTES				(0 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define ISAKMP_DELETE_PAYLOAD_FIXED_SIZE_BYTES				(8 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define ISAKMP_VENDOR_ID_PAYLOAD_FIXED_SIZE_BYTES			(0 + ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)




/***************************/
/***** DATA STRUCTURES *****/
/***************************/

/* ISAKMP RFC 2408, section 3.1.									*/
/* Enumerated type that specifies the type of a payload that is to	*/
/* be included in a particular IKE message.							*/
typedef enum ISAKMP_Payload_Type
	{
	ISAKMP_Payload_Type_Invalid				= -1,
	ISAKMP_Payload_Type_None				= 0,
	ISAKMP_Payload_Type_Sec_Assoc			= 1,
	ISAKMP_Payload_Type_Proposal			= 2,
	ISAKMP_Payload_Type_Transform			= 3,
	ISAKMP_Payload_Type_Key_Exchange		= 4,
	ISAKMP_Payload_Type_ID					= 5,
	ISAKMP_Payload_Type_Hash				= 8,
	ISAKMP_Payload_Type_Nonce				= 10,
	ISAKMP_Payload_Type_Delete				= 12,
	ISAKMP_Payload_Type_Vendor_ID			= 13,
	ISAKMP_Payload_Type_HAIPE_IKE_Topology	= 128,
	} ISAKMP_Payload_Type;


/* Enumerated type that specifies the type of a security association*/
/* attribute that is included in the list of SA attributes as part	*/
/* of the transform payload.  Some of these will be ISAKMP standards*/
/* and some of these will be custom based on the protocol that is	*/
/* making use of the functionality.									*/
typedef enum ISAKMP_SA_Attr_Type
	{
	ISAKMP_SA_Attr_Type_Invalid				= -1,
	ISAKMP_SA_Attr_Type_Encrypt_Alg			= 1,
	ISAKMP_SA_Attr_Type_Hash_Alg			= 2,
	ISAKMP_SA_Attr_Type_Auth_Method			= 3,
	ISAKMP_SA_Attr_Type_Group_Desc			= 4,
	ISAKMP_SA_Attr_Type_HAIPE_Class			= 16384,
	ISAKMP_SA_Attr_Type_HAIPE_Device_Type	= 16387,
	ISAKMP_SA_Attr_Type_HAIPE_Block_Size	= 16388,
	ISAKMP_SA_Attr_Type_HAIPE_Integ_Alg		= 16391,
	ISAKMP_SA_Attr_Type_HAIPE_Univ_ID		= 16392,
	ISAKMP_SA_Attr_Type_HAIPE_Conn_Type		= 16395,
	ISAKMP_SA_Attr_Type_HAIPE_Key_Update	= 16396,
	ISAKMP_SA_Attr_Type_HAIPE_CKL			= 16399,
	ISAKMP_SA_Attr_Type_HAIPE_Exc_Key		= 16400,
	ISAKMP_SA_Attr_Type_HAIPE_Encap_Mode	= 16403
	} ISAKMP_SA_Attr_Type;


/* ISAKMP RFC 2408, Section 3.1										*/
/* An ISAKMP message has a fixed header format followed by a		*/
/* variable number of payloads.  A fixed header simplifies parsing,	*/
/* providing the benefit of protocol parsing software that is less	*/
/* complex and easier to implement.  The fixed header contains the	*/
/* information required by the protocol to maintain state, process	*/
/* payloads and possibly prevent denial of service or replay attacks*/
typedef struct ISAKMP_Message_Header
	{
	int										initiator_cookie;	/* Cookie of entity that		*/
																/* initiated SA establishment,	*/
																/* notification, or deletion.	*/
	
	int										responder_cookie;	/* Cookie of entity that is		*/
																/* responding to an SA			*/
																/* establishment request, 		*/
																/* notification or deletion.	*/
	
	ISAKMP_Payload_Type						next_payload;		/* Indicates the type of the	*/
																/* first payload in the message.*/
	
	int										ike_major_version;	/* Indicates the major version	*/
																/* of the ISAKMP protocol in use*/

	int										ike_minor_version;	/* Indicates the minor version	*/
																/* of the ISAKMP protocol in use*/
	
	int										exchange_type;		/* Indiciates the type of		*/
																/* exchange being used.  This	*/
																/* dictates the message and		*/
																/* payload orderings in the		*/
																/* ISAKMP exchanges.			*/
	
	int										flags;				/* Indicates specific options	*/
																/* that are set for the ISAKMP	*/
																/* exchange.					*/
	
	int										message_id;			/* Unique message identifier	*/
																/* used to identify protocol	*/
																/* state during Phase 2			*/
																/* negotiations.  This value is	*/
																/* randomly selected by the		*/
																/* negotiator.					*/
	
	int										message_length;		/* Length of the total message	*/
																/* (header + payloads) in bytes	*/
	} ISAKMP_Message_Header;


/* ISAKMP RFC 2408, Section 3.2										*/
/* Each ISAKMP payload begins with a generic header, which provides	*/
/* a payload "chaining" capability and clearly defines the			*/
/* boundaries of a payload.											*/
typedef struct ISAKMP_Payload_Header
	{
	ISAKMP_Payload_Type						next_payload;	/* Identifier for the payload type	*/
															/* of the next payload in the		*/
															/* message.  if the current payload	*/
															/* is the last in the message, then	*/
															/* this will be 0.					*/
	
	int										reserved;		/* Unused: set to 0.				*/
	
	int										payload_length;	/* Length in bytes of the current	*/
															/* payload, including the generic	*/
															/* payload header.					*/
	} ISAKMP_Payload_Header;


/* Data structure used to represent data within an SA attribute		*/
/* when the AF flag for an attribute is set to 0.  In this			*/
/* type, the attribute value is of a variable size, so the			*/
/* value ptr can refer to any type of data.							*/
typedef struct ISAKMP_SA_Attr_Ext_Data
	{
	int										length;
	void*									value_ptr;
	} ISAKMP_SA_Attr_Ext_Data;


/* ISAKMP RFC 2408, Section 3.3										*/
/* These attributes are contained within an SA payload.  The format	*/
/* provides the flexibility for representation of many different	*/
/* types of information.  There can be multiple attributes within a	*/
/* payload.  The length of the attribute will either be 4 bytes, or	*/
/* defined by the attribute length field.							*/
typedef struct ISAKMP_SA_Attr
	{
	Boolean									af_flag;		/* Specifies format of the			*/
															/* attribute.  If set as 1, then	*/
															/* the attribute is a fixed size of	*/
															/* 4 bytes.  If set as 0, then the	*/
															/* size is dynamic.					*/
	
	ISAKMP_SA_Attr_Type						type;			/* Unique identifier for each type	*/
															/* of attribute.  These attributes	*/
															/* are defined as part of the DOI	*/
															/* specific information.			*/
	
	union													/* If the AF flag is set to 0, then	*/
		{													/* ext_data will be used, otherwise	*/
		int									value;			/* only the value portion will be	*/
		ISAKMP_SA_Attr_Ext_Data				ext_data;		/* needed.							*/
		} data;
	} ISAKMP_SA_Attr;


/* ISAKMP RFC 2408, Section 3.4										*/
/* Security Association payload is used to negotiate security		*/
/* attributes and to indicate the Domain of Interpretation (DOI) and*/
/* Situation under which negotiation is taking place.				*/
typedef struct ISAKMP_SA_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;	/* Generic payload header.		*/
	
	int										doi;			/* Identifies the DOI under which	*/
															/* this negotiation is taking place.*/
															
	int										situation_size;	/* NOT PART OF THE ACTUAL PAYLOAD.	*/
															/* USED FOR EFFICIENCY PURPOSES.	*/
	
	int										situation;		/**			VARIABLE LENGTH			**/
															/* A DOI-specific field that		*/
															/* identifies the situation under	*/
															/* which this negotiation is taking	*/
															/* place.  The Situation is used to	*/
															/* make policy decisions regarding	*/
															/* the security attributes being	*/
															/* negotiated.						*/
	} ISAKMP_SA_Payload;


/* ISAKMP RFC 2408, Section 3.5										*/
/* Proposal payload contains information used during SA negotiation.*/
/* The proposal consists of security mechanisms, or transforms to be*/
/* used to secure the communications channel.						*/
typedef struct ISAKMP_Proposal_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;		/* Generic payload header.	*/
	
	int										proposal_num;			/* Identifies the proposal	*/
																	/* number for the current	*/
																	/* payload.					*/
	
	int										protocol_id;			/* Specifices the protocol	*/
																	/* identifier for the		*/
																	/* current negotiation.		*/
	
	int										spi_size;				/* Length in bytes of the	*/
																	/* SPI as defined by the	*/
																	/* protocol ID.				*/
	
	int										num_transforms;			/* Specifies the number of	*/
																	/* transforms for the		*/
																	/* proposal.  Each of them	*/
																	/* is contained in a		*/
																	/* separate transform		*/
																	/* payload.					*/
	
	int										spi;					/** 	VARIABLE LENGTH		**/
																	/* The sending entity's SPI.*/

	int										total_transform_size;	/* NOT PART OF THE ACTUAL	*/
																	/* PAYLOAD.  USED FOR		*/
																	/* EFFICIENCY PURPOSES.		*/
	
	List*									transform_payload_lptr;	/* NOT PART OF THE ACTUAL	*/
																	/* PAYLOAD.  USED FOR		*/
																	/* EFFICIENCY PURPOSES.		*/
																	/* Contains a list of all	*/
																	/* transform payloads for	*/
																	/* this proposal.			*/
	} ISAKMP_Proposal_Payload;


/* ISAKMP RFC 2408, Section 3.6										*/
/* The Transform payload contains information used during SA		*/
/* negotation.  The transform payload consists of a specific		*/
/* security mechanism, or transforms, to be used to secure the		*/
/* communications channel.  The transform payload also contains the	*/
/* security association attributes associated with the specific		*/
/* transform.														*/
typedef struct ISAKMP_Transform_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;	/* Generic payload header.		*/
	
	int										transform_num;		/* Identifies the transform		*/
																/* number of the current payload*/
																/* If there is more than one	*/
																/* transform proposed for a		*/
																/* specific protocol within the	*/
																/* proposal payload, then each	*/
																/* transform payload will have a*/
																/* unique transform number.		*/
	
	int										transform_id;		/* Specifies the transform ID	*/
																/* for the protocol within the	*/
																/* current proposal.			*/
	
	int										reserved;			/* Unused: set to 0.			*/
	
	int										total_sa_attr_size;	/* NOT PART OF THE ACTUAL		*/
																/* PAYLOAD.  USED FOR EFFICIENCY*/
																/* PURPOSES.					*/

	List*									sa_attributes_lptr;	/** 	VARIABLE LENGTH			**/
																/* Contains the SA attributes	*/
																/* as defined for the transform	*/
																/* given in the transform ID	*/
																/* field.  Each SA attribute is	*/
																/* an ISAKMP_SA_Attr structure.	*/
	} ISAKMP_Transform_Payload;


/* ISAKMP RFC 2408, Section 3.7										*/
/* The Key Exchange payload supports a variety of key exchange		*/
/* techniques.  It is used to specify which key exchange technique	*/
/* will be used.													*/
typedef struct ISAKMP_Key_Exchange_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;	/* Generic payload header.		*/
	
	int										data_size;		/* NOT PART OF THE ACTUAL PAYLOAD.	*/
															/* USED FOR EFFICIENCY PURPOSES.	*/
	
	void*									data_ptr;		/** 		VARIABLE LENGTH			**/
															/* Data required to generate a		*/
															/* session key.  The interpretation	*/
															/* of this data is specified by the	*/
															/* DOI and the associate Key		*/
															/* Exchange algorithm.				*/
	} ISAKMP_Key_Exchange_Payload;


/* ISAKMP RFC 2408, Section 3.8										*/
/* The ID payload contains DOI-specific data used to exchange ID	*/
/* information.  This information is used for determining the		*/
/* identities of communicating peers and may be used for determining*/
/* authenticity of information.										*/
typedef struct ISAKMP_ID_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;	/* Generic payload header.		*/
	
	int										id_type;		/* Specifies the type of ID being	*/
															/* used.							*/
	
	int										doi_data;		/* Contains DOI-specific ID data.	*/
															/* If unused, set to 0.				*/
	
	int										data_size;		/* NOT PART OF THE ACTUAL PAYLOAD.	*/
															/* USED FOR EFFICIENCY PURPOSES.	*/
	
	void*									data_ptr;		/** 		VARIABLE LENGTH			**/
															/* Contains identity information.	*/
															/* The values for this field are	*/
															/* DOI-specific and the format is	*/
															/* specified by the ID type field.	*/
	} ISAKMP_ID_Payload;


/* ISAKMP RFC 2408, Section 3.11									*/
/* The Hash payload contains data generated by the hash function	*/
/* (selected during the SA establishment exchange), over some part	*/
/* of the message and/or ISAKMP state.  This payload must be used	*/
/* to verify the integrity of the data in an ISAKMP message or for	*/
/* authentication of the negotiating entities.						*/
typedef struct ISAKMP_Hash_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;	/* Generic payload header.		*/
	
	int										data_size;		/* NOT PART OF THE ACTUAL PAYLOAD.	*/
															/* USED FOR EFFICIENCY PURPOSES.	*/
	
	void*									data_ptr;		/** 		VARIABLE LENGTH			**/
															/* Data that results from applying	*/
															/* the hash routine to the ISAKMP	*/
															/* message and/or state.			*/
	} ISAKMP_Hash_Payload;


/* ISAKMP RFC 2408, Section 3.13									*/
/* The Nonce payload contains random data used to guarantee liveness*/
/* during an exchange and protect against replay attacks.  If nonces*/
/* are used by a particular key exchange, the use of the Nonce		*/
/* payload will be dictated by the key exchange.  Nonces may be		*/
/* transmitted as part of the key exchange data, or as a separate	*/
/* payload.  This is defined by the key exchange.					*/
typedef struct ISAKMP_Nonce_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;	/* Generic payload header.		*/
	
	int										data_size;		/* NOT PART OF THE ACTUAL PAYLOAD.	*/
															/* USED FOR EFFICIENCY PURPOSES.	*/
	
	void*									data_ptr;		/** 		VARIABLE LENGTH			**/
															/* Contains the random data			*/
															/* generated by the transmitting	*/
															/* entity.							*/
	} ISAKMP_Nonce_Payload;


/* ISAKMP RFC 2408, Section 3.15									*/
/* The Delete payload contains a protocol-specific SA identifier	*/
/* that the sender has removed from its SA database and is therefore*/
/* no longer valid.  It is possible to send multiple SPIs in a		*/
/* Delete payload, however each SPI must be for the same protocol.	*/
typedef struct ISAKMP_Delete_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;	/* Generic payload header.		*/
	
	int										doi;			/* Identifies the DOI under which	*/
															/* this deletion is taking place.	*/
	
	int										protocol_id;	/* Identifies which SAD to apply	*/
															/* the deletion to.					*/
	
	int										spi_size;		/* Size in bytes of the SPI as		*/
															/* defined by the protocol ID.		*/
	
	int										num_spi;		/* The number of SPIs contained in	*/
															/* the delete payload.				*/
	
	List*									spi_lptr;		/** 		VARIABLE LENGTH			**/
															/* Identifies the specific SAs to	*/
															/* delete.							*/
	} ISAKMP_Delete_Payload;


/* ISAKMP RFC 2408, Section 3.16									*/
/* The Vendor ID payload contains a vendor defined constant.  The	*/
/* constant is used by vendors to identify and recognize remote		*/
/* instances of their implementations.  This mechanism allows a		*/
/* vendor to experiment with new features while maintaining			*/
/* backwards compatibility.											*/
typedef struct ISAKMP_Vendor_ID_Payload
	{
	ISAKMP_Payload_Header*					payload_header_ptr;	/* Generic payload header.		*/
	
	int										vendor_id_size;	/* NOT PART OF THE ACTUAL PAYLOAD.	*/
															/* USED FOR EFFICIENCY PURPOSES.	*/
	
	void*									vendor_id_ptr;	/** 		VARIABLE LENGTH			**/
															/* Hash of the vendor string plus	*/
															/* the vendor version.				*/
	} ISAKMP_Vendor_ID_Payload;




/**********************************/
/***** PUBLIC MACRO FUNCTIONS *****/
/**********************************/

/** Byte Size Functions **/

#define isakmp_support_message_header_size_bytes(_message_header_ptr)				((int) ISAKMP_MESSAGE_HEADER_SIZE_BYTES)
#define isakmp_support_payload_header_size_bytes(_payload_header_ptr)				((int) ISAKMP_PAYLOAD_HEADER_SIZE_BYTES)
#define isakmp_support_sa_attr_size_bytes(_sa_attr_ptr)								((int) (_sa_attr_ptr->af_flag ? ISAKMP_SA_ATTR_FIXED_SIZE_BYTES : \
																						   (ISAKMP_SA_PAYLOAD_FIXED_SIZE_BYTES + _sa_attr_ptr->data.ext_data.length)))
#define isakmp_support_sa_payload_size_bytes(_sa_payload_ptr)						((int) (ISAKMP_SA_PAYLOAD_FIXED_SIZE_BYTES + _sa_payload_ptr->situation_size))
#define isakmp_support_proposal_payload_size_bytes(_proposal_payload_ptr)			((int) (ISAKMP_PROPOSAL_PAYLOAD_FIXED_SIZE_BYTES + _proposal_payload_ptr->spi_size + _proposal_payload_ptr->total_transform_size))
#define isakmp_support_transform_payload_size_bytes(_transform_payload_ptr)			((int) (ISAKMP_TRANSFORM_PAYLOAD_FIXED_SIZE_BYTES + _transform_payload_ptr->total_sa_attr_size))
#define isakmp_support_key_exchange_payload_size_bytes(_key_exchange_payload_ptr)	((int) (ISAKMP_KEY_EXCHANGE_PAYLOAD_FIXED_SIZE_BYTES + _key_exchange_payload_ptr->data_size))
#define isakmp_support_id_payload_size_bytes(_id_payload_ptr)						((int) (ISAKMP_ID_PAYLOAD_FIXED_SIZE_BYTES + _id_payload_ptr->data_size))
#define isakmp_support_hash_payload_size_bytes(_hash_payload_ptr)					((int) (ISAKMP_HASH_PAYLOAD_FIXED_SIZE_BYTES + _hash_payload_ptr->data_size))
#define isakmp_support_nonce_payload_size_bytes(_nonce_payload_ptr)					((int) (ISAKMP_NONCE_PAYLOAD_FIXED_SIZE_BYTES + _nonce_payload_ptr->data_size))
#define isakmp_support_delete_payload_size_bytes(_delete_payload_ptr)				((int) (ISAKMP_DELETE_PAYLOAD_FIXED_SIZE_BYTES + (_delete_payload_ptr->num_spi * _delete_payload_ptr->spi_size)))
#define isakmp_support_vendor_id_payload_size_bytes(_vendor_id_payload_ptr)			((int) (ISAKMP_VENDOR_ID_PAYLOAD_FIXED_SIZE_BYTES + _vendor_id_payload_ptr->vendor_id_size))


/** Bit Size Functions **/

#define isakmp_support_message_header_size(_message_header_ptr)						((int) (isakmp_support_message_header_size_bytes (_message_header_ptr) * 8))
#define isakmp_support_payload_header_size(_payload_header_ptr)						((int) (isakmp_support_payload_header_size_bytes (_payload_header_ptr) * 8))
#define isakmp_support_sa_attr_size(_sa_attr_ptr)									((int) (isakmp_support_sa_attr_size_bytes (_sa_attr_ptr) * 8))
#define isakmp_support_sa_payload_size(_sa_payload_ptr)								((int) (isakmp_support_sa_payload_size_bytes (_sa_payload_ptr) * 8))
#define isakmp_support_proposal_payload_size(_proposal_payload_ptr)					((int) (isakmp_support_proposal_payload_size_bytes (_proposal_payload_ptr) * 8))
#define isakmp_support_transform_payload_size(_transform_payload_ptr)				((int) (isakmp_support_transform_payload_size_bytes (_transform_payload_ptr) * 8))
#define isakmp_support_key_exchange_payload_size(_key_exchange_payload_ptr)			((int) (isakmp_support_key_exchange_payload_size_bytes (_key_exchange_payload_ptr) * 8))
#define isakmp_support_id_payload_size(_id_payload_ptr)								((int) (isakmp_support_id_payload_size_bytes (_id_payload_ptr) * 8))
#define isakmp_support_hash_payload_size(_hash_payload_ptr)							((int) (isakmp_support_hash_payload_size_bytes (_hash_payload_ptr) * 8))
#define isakmp_support_nonce_payload_size(_nonce_payload_ptr)						((int) (isakmp_support_nonce_payload_size_bytes (_nonce_payload_ptr) * 8))
#define isakmp_support_delete_payload_size(_delete_payload_ptr)						((int) (isakmp_support_delete_payload_size_bytes (_delete_payload_ptr) * 8))
#define isakmp_support_vendor_id_payload_size(_vendor_id_payload_ptr)				((int) (isakmp_support_vendor_id_payload_size_bytes (_vendor_id_payload_ptr) * 8))


/** Data Member Access Functions **/

#define isakmp_support_get_initiator_cookie(_message_header_ptr)					((int) (_message_header_ptr->initiator_cookie))
#define isakmp_support_get_responder_cookie(_message_header_ptr)					((int) (_message_header_ptr->responder_cookie))




/**************************************/
/***** PUBLIC FUNCTION PROTOTYPES *****/
/**************************************/

/** Package Initialization Functions **/

void							isakmp_support_package_init (void);


/** Constructor Functions **/

ISAKMP_Message_Header*			isakmp_support_message_header_create (int initiator_cookie,
																	  int responder_cookie,
																	  ISAKMP_Payload_Type next_payload,
																	  int ike_major_version,
																	  int ike_minor_version,
																	  int exchange_type,
																	  int flags,
																	  int message_id);

ISAKMP_Payload_Header*			isakmp_support_payload_header_create (ISAKMP_Payload_Type next_payload);

ISAKMP_SA_Attr*					isakmp_support_sa_attr_create (Boolean af_flag,
															   ISAKMP_SA_Attr_Type attr_type,
															   int value,
															   ISAKMP_SA_Attr_Ext_Data ext_data);

ISAKMP_SA_Payload*				isakmp_support_sa_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																  int doi,
																  int situation_size,
																  int situation);

ISAKMP_Proposal_Payload*		isakmp_support_proposal_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																		int proposal_num,
																		int protocol_id,
																		int spi_size,
																		int spi);

ISAKMP_Transform_Payload*		isakmp_support_transform_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																		 int transform_num,
																		 int transform_id);

ISAKMP_Key_Exchange_Payload*	isakmp_support_key_exchange_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																			int key_exchange_data_size,
																			void* key_exchange_data_ptr);

ISAKMP_ID_Payload*				isakmp_support_id_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																  int id_type,
																  int doi_data,
																  int id_data_size,
																  void* id_data_ptr);

ISAKMP_Hash_Payload*			isakmp_support_hash_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																	int hash_data_size,
																	void* hash_data_ptr);

ISAKMP_Nonce_Payload*			isakmp_support_nonce_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																	 int nonce_data_size,
																	 void* nonce_data_ptr);

ISAKMP_Delete_Payload*			isakmp_support_delete_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																	  int doi,
																	  int protocol_id,
																	  int spi_size);

ISAKMP_Vendor_ID_Payload*		isakmp_support_vendor_id_payload_create (ISAKMP_Payload_Header* payload_header_ptr,
																		 int vendor_id_size,
																		 void* vendor_id_ptr);


/** Destructor Functions **/

void							isakmp_support_message_header_destroy (ISAKMP_Message_Header* message_header_ptr);

void							isakmp_support_payload_header_destroy (ISAKMP_Payload_Header* payload_header_ptr);

void							isakmp_support_sa_attr_destroy (ISAKMP_SA_Attr* sa_attr_ptr);

void							isakmp_support_sa_payload_destroy (ISAKMP_SA_Payload* sa_payload_ptr);

void							isakmp_support_proposal_payload_destroy (ISAKMP_Proposal_Payload* proposal_payload_ptr);

void							isakmp_support_transform_payload_destroy (ISAKMP_Transform_Payload* transform_payload_ptr);

void							isakmp_support_key_exchange_payload_destroy (ISAKMP_Key_Exchange_Payload* key_exchange_payload_ptr);

void							isakmp_support_id_payload_destroy (ISAKMP_ID_Payload* id_payload_ptr);

void							isakmp_support_hash_payload_destroy (ISAKMP_Hash_Payload* hash_payload_ptr);

void							isakmp_support_nonce_payload_destroy (ISAKMP_Nonce_Payload* nonce_payload_ptr);

void							isakmp_support_delete_payload_destroy (ISAKMP_Delete_Payload* delete_payload_ptr);

void							isakmp_support_vendor_id_payload_destroy (ISAKMP_Vendor_ID_Payload* vendor_id_payload_ptr);


/** Copy Functions **/

ISAKMP_Message_Header*			isakmp_support_message_header_copy (ISAKMP_Message_Header* message_header_ptr,
																	int alloc_size);

ISAKMP_Payload_Header*			isakmp_support_payload_header_copy (ISAKMP_Payload_Header* payload_header_ptr,
																	int alloc_size);

ISAKMP_SA_Attr*					isakmp_support_sa_attr_copy (ISAKMP_SA_Attr* sa_attr_ptr,
															 int alloc_size);

ISAKMP_SA_Payload*				isakmp_support_sa_payload_copy (ISAKMP_SA_Payload* sa_payload_ptr,
																int alloc_size);

ISAKMP_Proposal_Payload*		isakmp_support_proposal_payload_copy (ISAKMP_Proposal_Payload* proposal_payload_ptr,
																	  int alloc_size);

ISAKMP_Transform_Payload*		isakmp_support_transform_payload_copy (ISAKMP_Transform_Payload* transform_payload_ptr,
																	   int alloc_size);

ISAKMP_Key_Exchange_Payload*	isakmp_support_key_exchange_payload_copy (ISAKMP_Key_Exchange_Payload* key_exchange_payload_ptr,
																		  int alloc_size);

ISAKMP_ID_Payload*				isakmp_support_id_payload_copy (ISAKMP_ID_Payload* id_payload_ptr,
																int alloc_size);

ISAKMP_Hash_Payload*			isakmp_support_hash_payload_copy (ISAKMP_Hash_Payload* hash_payload_ptr,
																  int alloc_size);

ISAKMP_Nonce_Payload*			isakmp_support_nonce_payload_copy (ISAKMP_Nonce_Payload* nonce_payload_ptr,
																   int alloc_size);

ISAKMP_Delete_Payload*			isakmp_support_delete_payload_copy (ISAKMP_Delete_Payload* delete_payload_ptr,
																	int alloc_size);

ISAKMP_Vendor_ID_Payload*		isakmp_support_vendor_id_payload_copy (ISAKMP_Vendor_ID_Payload* vendor_id_payload_ptr,
																	   int alloc_size);


/** Modifier Functions **/

void							isakmp_support_proposal_payload_add_transform (ISAKMP_Proposal_Payload* proposal_payload_ptr,
																			   ISAKMP_Transform_Payload* transform_payload_ptr);

ISAKMP_Transform_Payload*		isakmp_support_proposal_payload_remove_transform (ISAKMP_Proposal_Payload* proposal_payload_ptr);

void							isakmp_support_transform_payload_add_sa_attr (ISAKMP_Transform_Payload* transform_payload_ptr,
																			  ISAKMP_SA_Attr* sa_attr_ptr);

ISAKMP_SA_Attr*					isakmp_support_transform_payload_remove_sa_attr (ISAKMP_Transform_Payload* transform_payload_ptr);

int								isakmp_support_transform_payload_num_sa_attr (ISAKMP_Transform_Payload* transform_payload_ptr);

ISAKMP_SA_Attr*					isakmp_support_transform_payload_access_sa_attr (ISAKMP_Transform_Payload* transform_payload_ptr,
																				 int sa_attr_index);

void							isakmp_support_delete_payload_add_spi (ISAKMP_Delete_Payload* delete_payload_ptr,
																	   int spi);

int								isakmp_support_delete_payload_remove_spi (ISAKMP_Delete_Payload* delete_payload_ptr);




EXTERN_C_END




#endif /* HDR_ISAKMP_SUPPORT_H */
