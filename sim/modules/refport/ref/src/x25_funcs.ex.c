/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/x25/x25_funcs.ex.c (44197 bytes, 1259 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for cloud_encap.
 */
/* x25_funcs.ex.c -- External functions used by the X.25 process models */

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#include "opnet.h"
#include "x25_defs.h"
#include "x25_dce_defs.h"
#include "oms_pr.h"
#include <stdarg.h>			/* for x25_pk_send_local() */
#include <string.h>			/* for strlen, etc. */

Pmohandle		X25I_Winbuf_8_Pmh;
Pmohandle		X25I_Winbuf_128_Pmh;
Pmohandle		X25I_Winflags_8_Pmh;
Pmohandle		X25I_Winflags_128_Pmh;


void
x25_pk_decode (Packet* pkptr, X25T_PkInfo* pkiptr)
	{
	char			buffer [128];

	/** Decodes a X.25 packet that has been received from the		**/
	/** data link, returning the fields in the PkInfo structure.	**/
	FIN (x25_pk_decode (pkptr, pkiptr));
	
	/* Save a pointer to the packet in the info structure. */
	pkiptr->packet = pkptr;

	/* Obtain the total size of the packet. */
	pkiptr->length = (int) op_pk_total_size_get (pkptr);

	/* Check the packet's OPNET format. (Note that in addition to the	*/
	/* "x25" format, we also accept unformatted packets of length zero,	*/
	/* which are used to carry model-specific "out-of-band" messages.	*/
	op_pk_format (pkptr, buffer);
	if (strcmp (buffer, "NONE") == 0 && pkiptr->length == 0)
		{
		/* Accept unformatted zero-length packets by simply returning	*/
		/* them and letting the caller handle the decoding.				*/
		FOUT;
		}
	if (strcmp (buffer, "x25") != 0)
		{
		pkiptr->type = X25C_PT_ERROR;
		x25_error ("x25_pk_decode:  Received packet of incorrect OPNET format");
		FOUT;
		}

	/* Extract the fields common to all packet types. */
	if (op_pk_nfd_get (pkptr, "format", &pkiptr->format) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_get (pkptr, "channel", &pkiptr->channel) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_get (pkptr, "type", &pkiptr->type) == OPC_COMPCODE_FAILURE)
		{
		x25_fatal_error ("Unable to extract fields from packet.");
		}

	/* If tracing the external functions, display the common fields. */
	if (op_prg_odb_ltrace_active ("x25_funcs"))
		{
		sprintf (buffer, "format = %d, channel = %d, type = %#03o",
				 		  pkiptr->format, pkiptr->channel, pkiptr->type);
		op_prg_odb_print_major ("X25: Decoding received packet", buffer, OPC_NIL);
		}

	/* Check for "universal" errors which don't depend on the packet type. */
	if (pkiptr->length < 16 || !x25_format_valid (pkiptr->format))
		{
		pkiptr->type = X25C_PT_ERROR;
		if (op_prg_odb_ltrace_active ("x25_funcs"))
			{
			op_prg_odb_print_minor ("[Invalid length or format field]", OPC_NIL);
			};
		FOUT;
		}

	/* Based on the packet type, decode additional packet fields.			*/
	/* Note that certain packet type values have two names (DTE vs. DCE).	*/
	switch (pkiptr->type)
		{
		case X25C_PT_CALL_REQUEST:		/* also X25C_PT_INCOMING_CALL */
		case X25C_PT_CALL_ACCEPTED:		/* also X25C_PT_CALL_CONFIRM */
		    {
			if (op_pk_fd_get (pkptr, X25C_PFI_SETUP_SRC_ADDR, &pkiptr->u.setup.orig_addr)
					== OPC_COMPCODE_FAILURE ||
				op_pk_fd_get (pkptr, X25C_PFI_SETUP_DEST_ADDR, &pkiptr->u.setup.dest_addr)
					== OPC_COMPCODE_FAILURE ||
				op_pk_fd_get (pkptr, X25C_PFI_SETUP_FACILITIES, &pkiptr->u.setup.facil)
					== OPC_COMPCODE_FAILURE ||
				op_pk_fd_get (pkptr, X25C_PFI_SETUP_USER_DATA, &pkiptr->u.setup.user_data)
					== OPC_COMPCODE_FAILURE ||
			        op_pk_fd_get (pkptr, X25C_PFI_SETUP_LOC_APP_NAME, &pkiptr->u.setup.loc_app_name)
			                == OPC_COMPCODE_FAILURE ||
			        op_pk_fd_get (pkptr, X25C_PFI_SETUP_REM_APP_NAME, &pkiptr->u.setup.rem_app_name) 
			                == OPC_COMPCODE_FAILURE)
				{
				x25_fatal_error ("Unable to get fields from call request or confirmation packet.");
				}

			break;
			}

		case X25C_PT_CLEAR_REQUEST:		/* also X25C_PT_CLEAR_INDICATION */
		case X25C_PT_RESET_REQUEST:		/* also X25C_PT_RESET_INDICATION */
			{
			if (op_pk_fd_get (pkptr, X25C_PFI_CLR_CAUSE, &pkiptr->u.clear.cause)
					== OPC_COMPCODE_FAILURE ||
				op_pk_fd_get (pkptr, X25C_PFI_CLR_DIAG_CODE, &pkiptr->u.clear.code)
					== OPC_COMPCODE_FAILURE)
				{
				x25_fatal_error ("Unable to get fields from call clear or reset packet.");
				}
			break;
			}

		case X25C_PT_INTERRUPT:
			{
			if (op_pk_fd_get (pkptr, X25C_PFI_INT_DATA, &pkiptr->u.interrupt.user_data)
				== OPC_COMPCODE_FAILURE)
				{
				x25_fatal_error ("Unable to get user data from packet.");
				}
			break;
			}

		case X25C_PT_CLEAR_CONFIRM:
		case X25C_PT_RESET_CONFIRM:
		case X25C_PT_INT_CONFIRM:
			{
			/* These packet types have no additional fields. */
			break;
			}

		default:
			{
			/* These packet types are more complex to decode, because	*/
			/* the type field may also contain sequence numbers.		*/
			/* A mask must be used to extract the actual packet type.	*/
			if ((pkiptr->type & X25C_MASK_DATA) == X25C_PT_DATA)
				{
				/* DATA packet -- extract both sequence numbers and the M bit. */
				pkiptr->u.data.send_seq = (pkiptr->type & X25C_MASK_SEND) >> X25C_SHIFT_SEND;
				pkiptr->u.data.rcv_seq = (pkiptr->type & X25C_MASK_RCV) >> X25C_SHIFT_RCV;
				pkiptr->u.data.m_bit = (pkiptr->type & X25C_MASK_M_BIT) >> X25C_SHIFT_M_BIT;
				pkiptr->type &= X25C_MASK_DATA;
				if (op_prg_odb_ltrace_active ("x25_funcs"))
					{
					sprintf (buffer, "[Final type = %#03o]", pkiptr->type);
					op_prg_odb_print_minor (buffer, OPC_NIL);
					}
				}
			else if (x25_type_class (pkiptr->type) == X25C_TC_FLOW_CTL)
				{
				/* RR or RNR packet -- extract receive sequence number. */
				pkiptr->u.flow_ctl.rcv_seq = (pkiptr->type & X25C_MASK_RCV) >> X25C_SHIFT_RCV;
				pkiptr->type &= X25C_MASK_FLOW;
				if (op_prg_odb_ltrace_active ("x25_funcs"))
					{
					sprintf (buffer, "[Final type = %#03o]", pkiptr->type);
					op_prg_odb_print_minor (buffer, OPC_NIL);
					}
				}
			else
				{
				/* The packet type is unknown; the protocol is designed to			*/
				/* handle this error, though, so leave things alone.				*/
				/* (X25_PT_ERROR is used only when the packet itself is in error.)	*/
				}
			}
		}

	FOUT;
	}


void
x25_pk_send_local (int stream, int channel, int format, int pktype, ...)
	{
	va_list		ap;				/* argument pointer */
	int			iarg;			/* optional integer argument */
	Packet*		parg;			/* optional pointer argument */

	Packet*		pkptr;
	char		message [128];
	X25T_Address	loc_addr;
	X25T_Address	rem_addr;
	X25T_Address	src_temp_addr;
	X25T_Address	dest_temp_addr;
	char		*loc_app_name;
	char		*loc_app_temp_name;
	char		*rem_app_name;
	char		*rem_app_temp_name;

	/** Send a packet across the data link, to the "local" module			**/
	/** (as opposed to the "remote" end, across the network).				**/
	/** Optional type-specific arguments are passed as extra arguments. 	**/
	FIN (x25_pk_send_local (stream, channel, format, pktype, ...));

	/* Initialize the argument pointer, and retrieve the fixed arguments. */
	va_start (ap, pktype);

	/* Create the packet and fill in the common fields. */
	pkptr = op_pk_create_fmt ("x25");
	if (pkptr == OPC_NIL ||
		op_pk_nfd_set (pkptr, "format", format) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (pkptr, "channel", channel) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (pkptr, "type", pktype) == OPC_COMPCODE_FAILURE)
		{
		x25_fatal_error ("Unable to create or initialize packet.");
		}

	/* If tracing the external functions, display the common fields. */
	if (op_prg_odb_ltrace_active ("x25_funcs"))
		{
		sprintf (message, "format = %d, channel = %d, type = %#03o",
				 		  format, channel, pktype);
		op_prg_odb_print_major ("x25_funcs: Creating local packet", message, OPC_NIL);
		}

	/* Based on the packet type, include additional packet fields. */
	/* Note that certain packet type values have two names (DTE vs. DCE). */
	switch (pktype)
		{
		case X25C_PT_CALL_REQUEST:		/* also X25C_PT_INCOMING_CALL */
		case X25C_PT_CALL_ACCEPTED:		/* also X25C_PT_CALL_CONFIRM */
		    {
		    /* Add'l args: (X25T_Address) src addr; (X25T_Address) dest addr; (char *) app_name; (int) facilities	*/
		    /* (Packet *) user data, packet or OPC_NIL if none. 				*/
		    
                    /* Get the arguments. */
		    loc_addr = va_arg (ap, X25T_Address);
		    rem_addr = va_arg (ap, X25T_Address);
		    loc_app_name = va_arg (ap, char *);
		    rem_app_name = va_arg (ap, char *);

		    /* Allocate memory for the structures. */
		    src_temp_addr = (X25T_Address) op_prg_mem_alloc (sizeof (char) * (strlen (loc_addr) + 1)); 
		    dest_temp_addr = (X25T_Address) op_prg_mem_alloc (sizeof (char) * (strlen (rem_addr) + 1));
		    loc_app_temp_name = (char *) op_prg_mem_alloc (sizeof (char) * (strlen (loc_app_name) + 1));
		    rem_app_temp_name = (char *) op_prg_mem_alloc (sizeof (char) * (strlen (rem_app_name) + 1));
		    op_prg_mem_copy (loc_addr, src_temp_addr, (sizeof (char) * (strlen (loc_addr) + 1)));
		    op_prg_mem_copy (rem_addr, dest_temp_addr, (sizeof (char) * (strlen (rem_addr) + 1)));
		    op_prg_mem_copy (loc_app_name, loc_app_temp_name, (sizeof (char) * (strlen (loc_app_name) + 1)));
		    op_prg_mem_copy (rem_app_name, rem_app_temp_name, (sizeof (char) * (strlen (rem_app_name) + 1)));
		    
		    op_pk_fd_set(pkptr, X25C_PFI_SETUP_SRC_ADDR, OPC_FIELD_TYPE_STRUCT, src_temp_addr, X25C_ADDRESS_LENGTH + 4, 
			op_prg_mem_copy_create, op_prg_mem_free, strlen (loc_addr) + 1);
		    op_pk_fd_set(pkptr, X25C_PFI_SETUP_DEST_ADDR, OPC_FIELD_TYPE_STRUCT, dest_temp_addr, X25C_ADDRESS_LENGTH + 4, 
			op_prg_mem_copy_create, op_prg_mem_free, strlen (rem_addr)+ 1);
		    op_pk_fd_set(pkptr, X25C_PFI_SETUP_FACILITIES, OPC_FIELD_TYPE_INTEGER, va_arg (ap, int), X25C_FACILITIES_LENGTH + 8);
		    op_pk_fd_set(pkptr, X25C_PFI_SETUP_LOC_APP_NAME, OPC_FIELD_TYPE_STRUCT, loc_app_temp_name, X25C_ADDRESS_LENGTH + 4, 
			op_prg_mem_copy_create, op_prg_mem_free, strlen (loc_app_name) + 1);
		    op_pk_fd_set(pkptr, X25C_PFI_SETUP_REM_APP_NAME, OPC_FIELD_TYPE_STRUCT, rem_app_temp_name, X25C_ADDRESS_LENGTH + 4, 
			op_prg_mem_copy_create, op_prg_mem_free, strlen (rem_app_name) + 1);
			
		    if ((op_pk_fd_is_set (pkptr, X25C_PFI_SETUP_SRC_ADDR) == OPC_FALSE) ||
			(op_pk_fd_is_set (pkptr, X25C_PFI_SETUP_DEST_ADDR) == OPC_FALSE) ||
			(op_pk_fd_is_set (pkptr, X25C_PFI_SETUP_FACILITIES) == OPC_FALSE) ||
			(op_pk_fd_is_set (pkptr, X25C_PFI_SETUP_LOC_APP_NAME) == OPC_FALSE) ||
			(op_pk_fd_is_set (pkptr, X25C_PFI_SETUP_REM_APP_NAME) == OPC_FALSE))
			{
			x25_fatal_error ("Unable to set fields in new packet.");
			}

		    if ((parg = va_arg (ap, Packet *)) != OPC_NIL)
			{
			op_pk_fd_set(pkptr, X25C_PFI_SETUP_USER_DATA, OPC_FIELD_TYPE_PACKET, parg, -1);
	  
			if (op_pk_fd_is_set (pkptr, X25C_PFI_SETUP_USER_DATA) == OPC_FALSE)
			    {
			    x25_fatal_error ("Unable to set setup user data in new packet.");
			    }
			}
		    break;
		    }

		case X25C_PT_CLEAR_REQUEST:		/* also X25C_PT_CLEAR_INDICATION */
		case X25C_PT_RESET_REQUEST:		/* also X25C_PT_RESET_INDICATION */
			{
			/* Add'l args: (int) cause code; (int) diagnostic code. */
			op_pk_fd_set(pkptr, X25C_PFI_CLR_CAUSE, OPC_FIELD_TYPE_INTEGER, va_arg (ap, int), 8);
			op_pk_fd_set(pkptr, X25C_PFI_CLR_DIAG_CODE, OPC_FIELD_TYPE_INTEGER, va_arg (ap, int), 8);

			if (op_pk_fd_is_set (pkptr, X25C_PFI_CLR_CAUSE ) == OPC_FALSE ||
				op_pk_fd_is_set (pkptr, X25C_PFI_CLR_DIAG_CODE) == OPC_FALSE)
				{
				x25_fatal_error ("Unable to set cause or diagnostic code in new packet.");
				}
			break;
			}

		case X25C_PT_INTERRUPT:
			{
			/* Add'l arg: (Packet *) interrupt user data. */
			op_pk_fd_set(pkptr, X25C_PFI_INT_DATA, OPC_FIELD_TYPE_PACKET,va_arg (ap, Packet *), -1);

			if (op_pk_fd_is_set (pkptr, X25C_PFI_INT_DATA) == OPC_FALSE)
				{
				x25_fatal_error ("Unable to set interrupt user data in new packet.");
				}
			break;
			}

		case X25C_PT_CLEAR_CONFIRM:
		case X25C_PT_RESET_CONFIRM:
		case X25C_PT_INT_CONFIRM:
			{
			/* These packet types take no extra arguments. */
			break;
			}

		default:
			{
			/* These packet types are more complex to decode, because	*/
			/* the type field may also contain sequence numbers.		*/
			/* A mask must be used to extract the actual packet type.	*/
			if ((pktype & X25C_MASK_DATA) == X25C_PT_DATA)
				{
				/* Add'l args: (Packet *) user data packet; (int) length	*/
				/* (passed explicitly to support fragmented packets).		*/
				/* If packet is OPC_NIL, add the length to the bulk size	*/
				/* of the packet, instead of creating an empty packet.		*/
				parg = va_arg (ap, Packet *);
				iarg = va_arg (ap, int);
				if (parg == OPC_NIL)
					{
					op_pk_bulk_size_set (pkptr, iarg);
					}
				else
					{
					op_pk_fd_set (pkptr, X25C_PFI_DATA_USER_DATA, OPC_FIELD_TYPE_PACKET, parg, iarg);

					if (op_pk_fd_is_set (pkptr, X25C_PFI_DATA_USER_DATA) == OPC_FALSE)
						{
						x25_fatal_error ("Unable to set user data in new packet.");
						}
					}
				}
			else if (x25_type_class (pktype) == X25C_TC_FLOW_CTL)
				{
				/* These packets take no extra arguments, but we need to check */
				/* for this case to avoid generating a spurious error message below. */
				}
			else
				{
				/* Any other type value is an error in the X.25 model. */
				sprintf (message, "x25_pk_send_local: Unrecognized X.25 packet type [%#03o]", 
								  pktype);
				x25_fatal_error (message);
				}
			break;
			}
		}

	/* Send the packet to the data link. */
	op_pk_send (pkptr, stream);

	/* Clean up after the varargs pointer. */
	va_end (ap);

	FOUT;
	}


void
x25_pk_send_diag (int stream, int format, int code, int explan, int explan_len)
	{
	Packet*		pkptr;

	/** Construct and send a diagnostic packet.  The "explanation" field	**/
	/** can be in one of two different formats, with different lengths, so	**/
	/** the "explan_len" argument is used to set the correct field length.	**/
	FIN (x25_pk_send_diag (stream, format, code, explan, explan_len));

	/* Create the packet and fill in the common fields. */
	pkptr = op_pk_create_fmt ("x25");
	if (pkptr == OPC_NIL ||
		op_pk_nfd_set (pkptr, "format", format) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (pkptr, "channel", 0) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (pkptr, "type", X25C_PT_DIAGNOSTIC) == OPC_COMPCODE_FAILURE)
		{
		x25_fatal_error ("Unable to create or initialize diagnostic packet.");
		}

	/* Fill in the DIAGNOSTIC-specific extra fields. */
	op_pk_fd_set (pkptr, X25C_PFI_DIAG_CODE, OPC_FIELD_TYPE_INTEGER, code, 8);
	op_pk_fd_set (pkptr, X25C_PFI_DIAG_EXPLAN, OPC_FIELD_TYPE_INTEGER, explan, explan_len);

	if (op_pk_fd_is_set (pkptr, X25C_PFI_DIAG_CODE)== OPC_FALSE ||
		op_pk_fd_is_set (pkptr, X25C_PFI_DIAG_EXPLAN)== OPC_FALSE)
		{
		x25_fatal_error ("Unable to set diagnostic fields in new packet.");
		}

	/* Send the packet to the data link. */
	op_pk_send (pkptr, stream);

	FOUT;
	}


X25T_Data_Packet*
x25_dp_create (Packet* pkptr, int log_size, int format, int confirm_tag, int more_flag)
	{
	X25T_Data_Packet*	dp_ptr;
	static int			dp_defined = OPC_FALSE;
	static Pmohandle	dp_pmh;

	/** Allocate and return a new "Data Packet" structure, initialized from	**/
	/** the arguments, which is suitable for saving in an input buffer.		**/
	FIN (x25_dp_create (pkptr, log_size, format, confirm_tag, more_flag));

	/* "Pooled" memory is used to allocate data packets since they are	*/
	/* frequently created and destroyed. If the pooled memory object	*/
	/* has not yet been defined, do so now, prior to allocation. 		*/
	if (dp_defined == OPC_FALSE)
		{
		dp_pmh = op_prg_pmo_define ("X25 buffer data packet",
			sizeof (X25T_Data_Packet), 32);
			
		/* Prevent redundant definition.  */
		dp_defined = OPC_TRUE;
		}

	dp_ptr = (X25T_Data_Packet*) op_prg_pmo_alloc (dp_pmh);
	if (dp_ptr == OPC_NIL)
		{
		x25_fatal_error ("Unable to allocate data packet structure (X25T_Data_Packet).");
		}
	dp_ptr->packet = pkptr;
	dp_ptr->frag_size = log_size;
	dp_ptr->format = format;
	dp_ptr->tag = confirm_tag;
	dp_ptr->more_bit = more_flag;

	FRET (dp_ptr);
	}


int
x25_format_valid (int format)
	{
	int		retval;

	/** Returns 1 if the specified format field is valid, 0 otherwise. **/
	FIN (x25_format_valid (format));

	format &= X25C_GFI_FMT_MASK;
	retval = (format == X25C_GFI_MOD_8) || (format == X25C_GFI_MOD_128);

	FRET (retval);
	}

void
x25_pk_format_error (int stream, X25T_PkInfo* pkiptr, int format)
	{
	/** Handle a packet with a format error by sending an appropriate       **/
	/** diagnostic on the relevant "stream". The "format" argument should   **/
	/** be something suitable to pass to the "x25_pk_send_diag" function,   **/
	/** such as X25_GFI_BASE.                                               **/
	FIN (x25_pk_format_error (stream, pkiptr, format))

	if (pkiptr->type == X25C_PT_ERROR)
		{
		if (pkiptr->length < 16)
			x25_pk_send_diag (stream, format, 38, X25_DIAG_HEADER(pkiptr), 24);
		else if (!x25_format_valid (pkiptr->format))
			x25_pk_send_diag (stream, format, 40, X25_DIAG_HEADER(pkiptr), 24);
		}

	FOUT
	}   

int
x25_type_class (int ptype)
	{
	/** Returns a code representing the "packet type clase" corresponding	**/
	/** to the specified packet type; this is used when it is desirable to	**/
	/** handle a class of packet types in the same manner.					**/
	/** Note that certain packet type values have two names (DTE vs. DCE).	**/
	FIN (x25_type_class (ptype));

	switch (ptype)
		{
		case X25C_PT_INCOMING_CALL:			/* also X25C_PT_CALL_REQUEST */
		case X25C_PT_CALL_CONNECTED:		/* also X25C_PT_CALL_ACCEPTED */
			FRET (X25C_TC_SETUP);

		case X25C_PT_CLEAR_INDICATION:		/* also X25C_PT_CLEAR_REQUEST */
		case X25C_PT_CLEAR_CONFIRM:
			FRET (X25C_TC_CLEAR);

		case X25C_PT_INTERRUPT:
		case X25C_PT_INT_CONFIRM:
			FRET (X25C_TC_DATA_INTRPT);

		case X25C_PT_RESET_INDICATION:		/* also X25C_PT_RESET_REQUEST */
		case X25C_PT_RESET_CONFIRM:
			FRET (X25C_TC_RESET);

		case X25C_PT_RESTART_INDICATION:	/* also X25C_PT_RESTART_REQUEST */
		case X25C_PT_RESTART_CONFIRM:
			FRET (X25C_TC_RESTART);

		case X25C_PT_DIAGNOSTIC:
			FRET (X25C_TC_DIAGNOSTIC);

		case X25C_PT_REGIST_REQUEST:
		case X25C_PT_REGIST_CONFIRM:
			FRET (X25C_TC_REGIST);

		default:
			{
			/* Handle the types which have sequence numbers encoded in them. */
			if ((ptype & X25C_MASK_DATA) == X25C_PT_DATA)
				{
				FRET (X25C_TC_DATA_INTRPT);
				}
			else switch (ptype & X25C_MASK_FLOW)
				{
				case X25C_PT_RR:
				case X25C_PT_RNR:
				case X25C_PT_REJ:
					FRET (X25C_TC_FLOW_CTL);
				default:
					FRET (X25C_TC_UNKNOWN);
				}
			}
		}
	}


int
x25_between (int a, int b, int c)
	{
	/** Check whether b is between a and c, in a circular manner. **/
	FIN (x25_between (a, b, c))
	FRET (((a <= b) && (b <= c)) || ((c <= a) && (a <= b)) || ((b <= c) && (c <= a)));
	}


X25T_Address
x25_str_to_addr (char* addr_str)
	{
	/** Convert a string representing an X.25 model address to internal form. **/
	FIN (x25_str_to_addr (addr_str));

	/* Currently, addresses are just integers. */
	/* addr = atoi (addr_str); */
	/* The address are used to be integers now they are strings. */

	FRET (addr_str);
	}


/***** Error reporting functions *****/

/* NOTE: FIN and FOUT are deliberately omitted here in these	*/
/* functions, so they won't be visible in the error trace.		*/

void
x25_fatal_error (const char* message)
	{
	/** Report a fatal error by displaying a noisy message and halting the simulation. **/
	op_sim_message ("*** X25: FATAL ERROR", message);
	op_sim_end ("X25: Terminating simulation", "See previous box for error message", "", "");
	}

void
x25_error (const char* message)
	{
	/** Report an error by displaying a noisy message. **/
	op_sim_message ("*** X25: ERROR", message);
	}

void
x25_warning (const char* message)
	{
	/** Report a warning by displaying a quiet message. **/
	op_prg_odb_print_major ("*** X25: Warning", message, OPC_NIL);
	}

/***** Tracing functions. ******/
void
x25_dte_trace_msg(const char* message)		
        {
	if (op_prg_odb_ltrace_active ("x25_dte") || op_prg_odb_ltrace_active ("x25") ||
	    op_prg_odb_trace_active ())
	    op_prg_odb_print_minor (message, OPC_NIL);
	}
void
x25_dce_trace_msg(const char* message)		
        {
	if (op_prg_odb_ltrace_active ("x25_dce") || op_prg_odb_ltrace_active ("x25") ||
	    op_prg_odb_trace_active ())
	    op_prg_odb_print_minor (message, OPC_NIL);
	}

void
x25_funcs_trace_msg(const char* message)		
        {
	if (op_prg_odb_ltrace_active ("x25_funcs") || op_prg_odb_ltrace_active ("x25") ||
	    op_prg_odb_trace_active ())
	    op_prg_odb_print_minor (message, OPC_NIL);
	}



/***** X.25 channel manipulation routines *****/

/* The "root" argument in the following functions should be a state	*/
/* variable defined as "X25T_Chan_Grp root [X25C_NUM_GROUPS]". Each	*/
/* of these "channel groups" is either OPC_NIL or points to a block */
/* of 256 channel structure pointers; these pointers in turn either	*/
/* point to an active channel structure or are OPC_NIL. The			*/
/* "x25_channel_create" function is responsible for allocating the	*/
/* group blocks and the channel structures as necessary.			*/

X25T_Channel*
x25_channel_create (X25T_Chan_Grp root [], int chan_num)
	{
	int					i, group, index;
	static int			chan_defined = OPC_FALSE;
	static Pmohandle	chan_pmh;

	/** Return a pointer to a newly created channel structure with  **/
	/** the specified channel number, allocating memory as needed.	**/
	FIN (x25_channel_create (root, chan_num));

	/* Extract the group and channel indices from the channel number. */
	group = (chan_num & X25C_MASK_GROUP) >> X25C_SHIFT_GROUP;	
	index = (chan_num & X25C_MASK_LCHAN) >> X25C_SHIFT_LCHAN;

	/* If the specified group has not yet been allocated, do so. */
	if (root [group] == OPC_NIL)
		{
		root [group] = (X25T_Chan_Grp) op_prg_mem_alloc (X25C_GROUP_SIZE * sizeof (X25T_Channel*));
		if (root [group] == OPC_NIL)
			{
			x25_fatal_error ("Unable to allocate channel group.");
			}
		for (i = 0; i < X25C_GROUP_SIZE; i++)
			{
			root [group][i] = OPC_NIL;
			}
		}

	/* Make sure the channel has not already been allocated. */
	if (root [group][index] != OPC_NIL)
		{
		x25_error ("x25_channel_create: Specified channel already exists");
		FRET (OPC_NIL);
		}

	/* "Pooled" memory is used to allocate channels since they are		*/
	/* frequently created  and destroyed. If the pooled memory object	*/
	/* has not yet been defined, do so now, prior to allocation. 		*/
	if (chan_defined == OPC_FALSE)
		{
		chan_pmh = op_prg_pmo_define ("X25 Channel", sizeof (X25T_Channel), 32);
			
		/* Prevent redundant definition.  */
		chan_defined = OPC_TRUE;
		}

	/* Allocate the channel structure and return it. */
	root [group][index] = (X25T_Channel*) op_prg_pmo_alloc (chan_pmh);
	if (root [group][index] == OPC_NIL)
		x25_fatal_error ("Unable to allocate channel.");
	root [group][index]->number = chan_num;

	FRET (root [group][index]);
	}


X25T_Channel*
x25_channel_get (X25T_Chan_Grp root [], int chan_num)
	{
	X25T_Channel*	chan_ptr = OPC_NIL;
	int				group, index;

	/** Return a pointer to the channel structure with the given	**/
	/** channel number, or OPC_NIL if it hasn't been allocated yet.	**/
	FIN (x25_channel_get (root, chan_num));

	/* Extract the group and channel indices from the channel number. */
	group = (chan_num & X25C_MASK_GROUP) >> X25C_SHIFT_GROUP;	
	index = (chan_num & X25C_MASK_LCHAN) >> X25C_SHIFT_LCHAN;

	if (root [group] != OPC_NIL)
		{
		chan_ptr = root [group][index];
		}

	FRET (chan_ptr);
	}


void
x25_channel_free (X25T_Chan_Grp root [], int chan_num)
	{
	X25T_Channel*	chan_ptr = OPC_NIL;
	int				group, index;

	/** Deallocate the channel with the given channel		**/
	/** number, destroying its process at the same time.	**/
	FIN (x25_channel_free (root, chan_num));

	/* Extract the group and channel indices from the channel number. */
	group = (chan_num & X25C_MASK_GROUP) >> X25C_SHIFT_GROUP;	
	index = (chan_num & X25C_MASK_LCHAN) >> X25C_SHIFT_LCHAN;

	if (root [group] != OPC_NIL)
		{
		/* Get the pointer to the channel. */
		chan_ptr = root [group][index];
		if (chan_ptr != OPC_NIL)
			{
			/* Destroy the OPNET sub-process. */
			if (op_pro_destroy (chan_ptr->process) == OPC_COMPCODE_FAILURE)
				{
				x25_warning ("Unable to destroy channel process.");
				}

			/* Deallocate the memory for the channel structure. */
			/* First the string pointers. */
			op_prg_mem_free (chan_ptr->local_addr);
			op_prg_mem_free (chan_ptr->remote_addr);
			op_prg_mem_free (chan_ptr->loc_app_name);
			op_prg_mem_free (chan_ptr->rem_app_name);
			
			/* Deallocate the channel itself. */
			op_prg_mem_free (chan_ptr);

			/* Mark this entry as free, so that a future connection */
			/* can use this channel. */
			root [group][index] = OPC_NIL;
			}
		}

	FOUT;
	}


X25T_Channel*
x25_channel_lookup (X25T_Chan_Grp root [], 
					X25T_Address local_addr, 
					X25T_Address remote_addr, 
					const char* loc_app_name, 
					const char* rem_app_name)
	{
	X25T_Channel*	chan_ptr = OPC_NIL;
	int				group, index;

	/** Look up and return the channel with the specified addressing info,	**/
	/** or OPC_NIL if none is found. (There's an implicit assumption that	**/
	/** any such channel is unique.)										**/
	FIN (x25_channel_lookup (root, local_addr, remote_addr, loc_app_name, rem_app_name));

	/* Loop through the channel groups. */
	for (group = 0; group < X25C_NUM_GROUPS; group++)
		{
		/* If this group hasn't been allocated yet, skip it. */
		if (root [group] == OPC_NIL)
			continue;

		/* Loop through the channels in this group. */
		for (index = 0; index < X25C_GROUP_SIZE; index++)
			{
			chan_ptr = root [group][index];

			/* If this channel hasn't been allocate yet, skip it. */
			if (chan_ptr == OPC_NIL)
				continue;
		
			/* If we've found the right channel, return it. */
			if ((strcmp (chan_ptr->local_addr, local_addr) == 0) && 
				(strcmp (chan_ptr->remote_addr, remote_addr)==0) && 
				(strcmp (chan_ptr->loc_app_name, loc_app_name) == 0) && 
			    (strcmp (chan_ptr->rem_app_name, rem_app_name)==0))
				FRET (chan_ptr);
			}
		}

	/* No such channel found; return OPC_NIL. */
	FRET (OPC_NIL);
	}


/***** X25 Functions Used for Addressing *****/
void
x25_address_resolve (Objid module_id, const char * attr_name)
	{
	Addr_Info*	addr_info_ptr;
	Addr_Info*	tmp_addr_info_ptr;
	int				i, list_size;
	char			error_message [256];
	char			address[256];
	static List		*address_list = OPC_NIL;
	static int	max_address = 0;

	/** This procedure resolves the  address.  This includes **/
	/** verifying that the address is unique (if statically 	**/
	/** defined) and choices a unique one (if auto-select is 	**/
	/** indicated by a value of -2).  If two statically defined	**/
	/** addresses are determined to be the same, then the 		**/
	/** simulation is terminated with an appropriate error 		**/
 	/** message.							**/

	FIN (x25_address_resolve (module_id, attr_name));

	/* Determine if the list is set. */
	if (address_list == OPC_NIL)
	    {
	    /* Create the list. */
	    address_list = op_prg_list_create();
	    }
	
	if (address_list == OPC_NIL)
	    {
	    op_sim_end ("Unable to allocate list.",OPC_NIL,OPC_NIL, OPC_NIL);
	    }
	
	/* Allocate an address info data structure. */
	addr_info_ptr = (Addr_Info*) op_prg_mem_alloc (sizeof (Addr_Info));

	/* Set the module id. */
	addr_info_ptr->module_id = module_id;

	/* Set address pointer. */
	op_ima_obj_attr_get (module_id, attr_name, address);
	
	/* Determine if the address requires selection. */
	if (strcmp (address, "Auto Assigned") == 0)
	    {
	    /* Allocate memory for the string. */
	    /* The value of 20 allocates a 20 character array. */
	    /* This will allow integer values from 0 to 10^(19)-1 */
	    addr_info_ptr->address = (X25T_Address) op_prg_mem_alloc (sizeof (char) * 20);

	    /* Set the address to the maximum value and increment. */
	    sprintf (addr_info_ptr->address, "%d", max_address);
	    max_address++;
	    
	    /* Note that this value was chosen dynamically. */
	    addr_info_ptr->type = ADDR_DYNAMIC;
	    
	    /* Update the "address" attribute value to match. */
	    if (op_ima_obj_attr_set (module_id, attr_name, addr_info_ptr->address) == OPC_COMPCODE_FAILURE)
		op_sim_end ("Unable to update address attribute.", "", "", "");
	    }
	else
	    {
	    /* The address was specified statically.  Verify that is 	*/
	    /* is unique.  Update the max address if required.			*/
	    /* Allocate memory for the string. */
	    addr_info_ptr->address = (X25T_Address) op_prg_mem_alloc (sizeof (char) * (strlen (address) + 1));
	    op_prg_mem_copy (address, addr_info_ptr->address, (sizeof (char) * (strlen (address) + 1)));
	    
	    /* Loop through the existing addresses.						*/
	    list_size = op_prg_list_size (address_list);
	    for (i = 0; i < list_size; i++)
		{
		/* Obtain the i-th address entry. */
		tmp_addr_info_ptr = (Addr_Info*) op_prg_list_access (address_list, i);
		
		/* Check if the addresses match. */
		if (tmp_addr_info_ptr != OPC_NIL && strcmp (tmp_addr_info_ptr->address, addr_info_ptr->address) == 0)
		    {
		    /* The addresses match; determine the existing address 	*/
		    /* was chosen dynamically; if so, change its value.		*/
		    if (tmp_addr_info_ptr->type == ADDR_DYNAMIC)
				{
				/* This was chosen dynamically; assign a new unique value. */
				sprintf (tmp_addr_info_ptr->address, "%d", (max_address)++);
				
				/* Update the module's "address" attribute to match. */
				if (op_ima_obj_attr_set (tmp_addr_info_ptr->module_id, attr_name, 
				    tmp_addr_info_ptr->address) == OPC_COMPCODE_FAILURE)
				    {
				    op_sim_end ("Unable to update address attribute.", "", "", "");
				    }
				
				/* Break out of loop, since no other address will	*/
				/* be the same.										*/
				break;
				}
		    else
				{
				/* The addresses match, which is an error condition.*/
				/* All X25 addresses must be unique within an OPNET network. Issue error	*/
				/* message and terminate simulation.				*/
				sprintf (error_message, 
				    "X25 modules (object IDs %d and %d) have the same X25 address (%s).", 
				    tmp_addr_info_ptr->module_id, module_id, (char*) addr_info_ptr->address);
				op_sim_end (error_message,
				    "X25 addresses must be unique within an OPNET subnet.  One of the addresses must be changed,",
				    "so that the X25 models will run properly.", "");
				}
		    }		
		}
	    
	    /* There were no conflicting static address assignments. 	*/
	    /* Set address type in the data structure.					*/
	    addr_info_ptr->type = ADDR_STATIC;
	    }
	
	/* Store the address information in the address list. */
	op_prg_list_insert (address_list, addr_info_ptr, OPC_LISTPOS_TAIL);

	FOUT
	}

/***** Address Table Functions. *****/

List *
x25_dce_dte_build_table (X25T_Address address_name, Objid dce_mod_id)
    {
    int					num_nodes;
    int					i,j;
    List				*proc_record_handle_list_ptr;
    List				*x25_addr_list_ptr;
    Objid				conn_node_id;
    Objid				mod_id;
    Objid				node_id;
    Objid				tx_mod_id;
    Objid				lapb_id;
    Objid				strm_id;
    int					num_out_strm_dte;
    int					num_out_strm_lapb;
    int					num_out_strm_dce;
    int					tx_count;
    int					queue_count;
    int					lapb_count;
    int					check_strm;
    int					record_handle_list_size;
    OmsT_Pr_Handle		process_record_handle;
    X25T_Addr_Map_Info	*temp_addr_map_ptr;
    List				*local_list_ptr;
    X25T_DCE_Addr_Info	*temp_addr_dce_ptr;
    X25T_Address		temp_dte_addr;

    /* This function is called by the DCE. */
    /* The DCE Address name and Node Objid are passed in. */
    /* The function searches for all corresponding DTE's. */
    /* It returns a List of all DTE connected. */
    /* It also stores the information in a global list. */
    
    FIN (x25_dce_dte_build_table (address_name, dce_mod_id))

    /* Get the pointer to the global list. */
    x25_addr_list_ptr = x25_address_mapping_list ();

    /* Initalize the local list. */
    local_list_ptr = op_prg_list_create ();

    /* Get the node id. */
    node_id = op_topo_parent (dce_mod_id);

    /* Count the number of Nodes connected to this node. */
    /* There may be any number of DTE (not less than 1) and */
    /* any number of HUBS or remote DCE. */

    num_nodes = op_topo_assoc_count (node_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX);

    for (i = 0; i < num_nodes; i++)
	{
	/* Get the Connected nodes ID. */
	conn_node_id = op_topo_assoc (node_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, i);

	/* All process should have registered by this time. */
	/* Figure out if this node is a DTE, DCE, or HUB. */
	proc_record_handle_list_ptr = op_prg_list_create ();

	/* Check if it's a Remote DCE. */
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, "node objid", OMSC_PR_OBJID, conn_node_id, 
	    "x25_type", OMSC_PR_STRING, "DCE", OPC_NIL);
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	if (record_handle_list_size == 1)
	    {
	    /* This node contains a remote DCE */
	    op_prg_mem_free (proc_record_handle_list_ptr);
	    continue;
	    }
	/* Since it's better to be safe. Deallocate the list then create a new one. */
	op_prg_mem_free (proc_record_handle_list_ptr);
	proc_record_handle_list_ptr = op_prg_list_create ();

	/* Check if it's a HUB. */
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, "node objid", OMSC_PR_OBJID, conn_node_id, 
	    "x25_type", OMSC_PR_STRING, "RTE", OPC_NIL);
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	if (record_handle_list_size == 1)
	    {
	    /* This node contains a HUB */
	    op_prg_mem_free (proc_record_handle_list_ptr);
	    continue;
	    }

	/* Since it's better to be safe. Deallocate the list then create a new one. */
	op_prg_mem_free (proc_record_handle_list_ptr);
	proc_record_handle_list_ptr = op_prg_list_create ();

	/* Check if it's a DTE. */
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, "node objid", OMSC_PR_OBJID, conn_node_id, 
	    "x25_type", OMSC_PR_STRING, "DTE", OPC_NIL);
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	
	if (record_handle_list_size == 1)
	    {
	    /* This node contains a DTE */
	    /* Allocate memory for this strcuture. */
	    temp_addr_map_ptr = (X25T_Addr_Map_Info *) op_prg_mem_alloc (sizeof (X25T_Addr_Map_Info));
	    temp_addr_map_ptr->dce_objid = node_id;

	    /* Allocate memory for these string structures. */
	    /* Allocate memory for 256 character array. */
	    temp_addr_map_ptr->dce_address = (X25T_Address) op_prg_mem_alloc (sizeof (char) * (strlen (address_name) + 1));
	    temp_dte_addr = (X25T_Address) op_prg_mem_alloc (MAX_STRING);
	    op_prg_mem_copy (address_name, temp_addr_map_ptr->dce_address, strlen (address_name) + 1);

	    /* Get the Address of DTE process. */
	    process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);

	    if (oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &mod_id) ==
				OPC_COMPCODE_FAILURE)
			{
			x25_fatal_error ("Unable to get DTE Module Objid for Table.");
			}
	    
	    if (op_ima_obj_attr_get (mod_id, "X25 DTE Address", temp_dte_addr) == OPC_COMPCODE_FAILURE)
			{
			x25_fatal_error ("Unable to get DTE Address for Table.");
			}

	    /* To make better use of memory. Only allocate the exact number of blocks needed. */
	    /* After that is done, free the temporary memory. */
	    temp_addr_map_ptr->dte_address = (X25T_Address) op_prg_mem_alloc (sizeof (char) * (strlen (temp_dte_addr) + 1));
	    op_prg_mem_copy (temp_dte_addr, temp_addr_map_ptr->dte_address, strlen (temp_dte_addr) + 1);
	    op_prg_mem_free (temp_dte_addr);

	    /* Insert in the list. */
	    op_prg_list_insert (x25_addr_list_ptr, temp_addr_map_ptr, OPC_LISTPOS_TAIL);
	    
	    /* Get the rest of the information for the local list. */
   	    /* Allocate memory for the local structure. */
	    temp_addr_dce_ptr = (X25T_DCE_Addr_Info *) op_prg_mem_alloc (sizeof (X25T_DCE_Addr_Info));
	    temp_dte_addr = (X25T_Address) op_prg_mem_alloc (sizeof (char) * MAX_STRING);
	    
	    if (op_ima_obj_attr_get (mod_id, "X25 DTE Address", temp_dte_addr) == OPC_COMPCODE_FAILURE)
			{
			x25_fatal_error ("Unable to get DTE Address for Local DCE List.");
			}
	    if (op_ima_obj_attr_get (mod_id, "LTC", &temp_addr_dce_ptr->low_two_way_channel) == OPC_COMPCODE_FAILURE)
			{
			x25_fatal_error ("Unable to get DTE LTC for Local DCE List.");
			}
	    if (op_ima_obj_attr_get (mod_id, "HTC", &temp_addr_dce_ptr->high_two_way_channel) == OPC_COMPCODE_FAILURE)
			{
			x25_fatal_error ("Unable to get DTE HTC for Local DCE List.");
			}
	    /* To make better use of memory. Only allocate the exact number of blocks needed. */
	    /* After that is done, free the temporary memory. */
	    temp_addr_dce_ptr->dte_address = (X25T_Address) op_prg_mem_alloc (sizeof (char) * (strlen (temp_dte_addr) + 1));
	    op_prg_mem_copy (temp_dte_addr, temp_addr_dce_ptr->dte_address, (sizeof (char) * (strlen (temp_dte_addr) + 1)));
	    op_prg_mem_free (temp_dte_addr);

	    /* Also need the outgoing stream index from the DCE. */
	    /* Trace this DTE back to the DCE using the Topology Package. */
	    /* Assuming Point to Point Links. */
	    num_out_strm_dte = op_topo_assoc_count (mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);
	    for (j = 0; j < num_out_strm_dte; j ++)
			{
			strm_id = op_topo_assoc (mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, j);
			if (op_ima_obj_attr_get (strm_id, "src stream", &check_strm) == OPC_COMPCODE_FAILURE)
			    x25_fatal_error ("Unable to get src stream attribute off DTE stream. ");
			if (check_strm == 0)
			    break;
			}
	    /* If the whole for loop was checked there is no stream with src stream X25C_DTE_HL_INSTREAM */
	    /* This will cause the program to abort; flag the error now. */
	    if (j == num_out_strm_dte)
			{
			/* Unable to find stream from DTE to the network layer. */
			x25_fatal_error ("No stream from DTE with index X25C_DTE_HL_INSTRM (0)");
			}
	
	    /* The lower layer out stream of DTE is bound to index 0 */
	    /* The for loop should stop at the stream with index 0. */
	    /* Get the LAPB module id. */
	    mod_id = op_topo_assoc (strm_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE, 0);
	    if (mod_id == OPC_OBJID_INVALID)
			x25_fatal_error ("Unable to get LAPB Queue Module ID. ");

	    /* Get the LAPB TX module id. */
	    tx_count = op_topo_assoc_count (mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX);
	    if (tx_count != 1)
			x25_fatal_error ("Expecting ONE (1) Point to Point Transmitter from LAPB. ");
	    tx_mod_id = op_topo_assoc (mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);
	    if (tx_mod_id == OPC_OBJID_INVALID)
			x25_fatal_error ("Unable to get LAPB Transmitter Module ID. ");
	    
	    /* Get the receiver connected to this transmitter. */
	    /* Expecting only one RX connected to the TX. */
	    mod_id = op_topo_assoc (tx_mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
	    if (mod_id == OPC_OBJID_INVALID)
			x25_fatal_error ("Unable to get LAPB Receiver Module ID. ");
	    
        /* Get the LAPB Module ID. */
	    /* This lapb is inside the DCE. This is the Lapb that handles packets going to this DTE should */
	    lapb_count = op_topo_assoc_count (mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE);
	    if (lapb_count != 1)
			x25_fatal_error ("Expecting ONE (1) LAPB Queue Module connected to Point to Point Receiver. ");
	    lapb_id = op_topo_assoc (mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE, 0);
	    if (lapb_id == OPC_OBJID_INVALID)
			x25_fatal_error ("Unable to get LAPB Module ID in Local DCE. ");
	    
	    /* Getting the stream of the Lapb --> DCE */
	    num_out_strm_lapb = op_topo_assoc_count (lapb_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);
	    for (j = 0; j < num_out_strm_lapb; j++)
			{
			strm_id = op_topo_assoc (lapb_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, j);
			if (op_ima_obj_attr_get (strm_id, "src stream", &check_strm) == OPC_COMPCODE_FAILURE)
			    {
			    x25_fatal_error ("Unable to get Src Stream from outgoing LAPB Stream.");
			    }
			if (check_strm == 0)
			    break;
			}
	    /* Again the Lapb to the DCE is a hradcoded value of 0 */
	    /* Flag the error is this is not the case. */
	    if (j == num_out_strm_lapb)
			x25_fatal_error ("Unable to get stream going from LAPB to DCE.");

	    mod_id = op_topo_assoc (lapb_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PROC, 0);
	    if ((mod_id == OPC_OBJID_INVALID) || (mod_id != dce_mod_id))
			{
			x25_fatal_error ("The local LAPB does not connect to the DCE.");
			}

	    /* This whole part was to make sure of the expected topology. */
	    /* Now get the last part of the structure, which is the out stream for the lapb. */
	    /* This lapb is connected to the DTE. */
	    num_out_strm_dce = op_topo_assoc_count (dce_mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);
	    for (j = 0; j < num_out_strm_dce; j++)
			{
			strm_id = op_topo_assoc (dce_mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, j);
			if (strm_id == OPC_OBJID_INVALID)
			    x25_fatal_error ("Unable to get stream Objid from outgoing local DCE.");
			queue_count = op_topo_assoc_count (strm_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE);
			if (queue_count == 0)
			    continue;
			mod_id = op_topo_assoc (strm_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE, 0);
			if (lapb_id == mod_id)
			    break;
			}
	    if (j == num_out_strm_dce)
			x25_fatal_error ("Unable to get corresponding LAPB connection from DCE. ");
	    if (op_ima_obj_attr_get (strm_id, "src stream", &temp_addr_dce_ptr->data_link_index) == OPC_COMPCODE_FAILURE)
			x25_fatal_error ("Unable to get index of outgoing DCE --> LAPB connection");

	    /* Insert in the local list. */
	    op_prg_list_insert (local_list_ptr, temp_addr_dce_ptr, OPC_LISTPOS_TAIL);

	    }
	/* The node contains none of the three expected. */
	/* Ignore this and assume the node belongs there. */
	op_prg_mem_free (proc_record_handle_list_ptr);
	}

    if (op_prg_list_size (local_list_ptr) == 0)
		{
		/* No DTE were connected. */
		x25_fatal_error ("DCE process not connected to any DTE.");
		}
	
    /* Sort the list before returning it. */
    op_prg_list_sort (local_list_ptr, x25_local_list_sort);

    FRET (local_list_ptr)
    }
	    
Objid
x25_objid_from_addr (X25T_Address addr_name)
    {
    List		*x25_addr_list_ptr;
    int			list_size;
    int			i;
    X25T_Addr_Map_Info	*temp_addr_ptr;

    /* This function returns a Objid of a DCE. */
    /* The address name passed in can be the DCE a DTE. */
    FIN (x25_objid_from_addr (addr_name))

    /* Get the pointer to the global list. */
    x25_addr_list_ptr = x25_address_mapping_list ();

    /* Get the list of the list */
    list_size = op_prg_list_size (x25_addr_list_ptr);

    for (i = 0; i < list_size; i++)
		{
		temp_addr_ptr = (X25T_Addr_Map_Info *) op_prg_list_access (x25_addr_list_ptr, i);
		
		/* Check to see if either DCE or DTe match the name */
		if ((strcmp (temp_addr_ptr->dce_address, addr_name) == 0) || (strcmp (temp_addr_ptr->dte_address, addr_name) == 0))
		    FRET (temp_addr_ptr->dce_objid)
		}
    FRET (OPC_OBJID_INVALID)
    }

List *
x25_address_mapping_list (void)
    {
    /* This function creates the List */
    static 	List	*x25_address_mapping_list_ptr;
    static	Boolean	list_init = OPC_FALSE;
    
    FIN (x25_address_mapping_list_init ())
	
    if (!list_init)
		{
		list_init = OPC_TRUE;
		x25_address_mapping_list_ptr = op_prg_list_create ();
		}
    FRET (x25_address_mapping_list_ptr)
    }


int
x25_local_list_sort (const void* ptr1, const void* ptr2)
    {
	X25T_DCE_Addr_Info* 	elem1 = (X25T_DCE_Addr_Info *) ptr1;
	X25T_DCE_Addr_Info* 	elem2 = (X25T_DCE_Addr_Info *) ptr2;
	
    /* This will sort the list so that it is in order of LTC. */
    /* This will make it easier to search for overlapping channels. */
    FIN (x25_local_list_sort (elem1, elem2))

    if (elem1->low_two_way_channel < elem2->low_two_way_channel)
		{
		FRET (1);
		}
    else if (elem1->low_two_way_channel > elem2->low_two_way_channel)
		{
		FRET (-1);
		}
    else
		{
		FRET (0);
		}
    }
