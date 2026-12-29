/* See encap_req_ptr_probe.h. PROVENANCE: ours. */
#include <opnet.h>
#include <string.h>
#include <ip_addr_v4.h>

#include "encap_req_ptr_probe.h"

/* tcp_v3.h:219-224, TcpT_Ip_Encap_Req_Ici_Info, and tcp_manager_v3.pr.c:64. */
static struct
	{
	Ici*			ip_encap_req_ici_ptr;
	InetT_Address	dest_addr;
	InetT_Address	src_addr;
	} erp_info;

static InetT_Address
erp_v4 (unsigned int v4)
	{
	InetT_Address a;
	memset (&a, 0, sizeof (a));
	a.addr_family = InetC_Addr_Family_v4;
	a.address.ipv4_addr = v4;
	return a;
	}

int
erp_tx_setup (void)
	{
	erp_info.dest_addr = erp_v4 (0);
	erp_info.src_addr = erp_v4 (0);
	erp_info.ip_encap_req_ici_ptr = op_ici_create ("inet_encap_req");
	if (erp_info.ip_encap_req_ici_ptr == OPC_NIL) return 0;
	if ((op_ici_attr_set (erp_info.ip_encap_req_ici_ptr, "dest_addr", &(erp_info.dest_addr)) == OPC_COMPCODE_FAILURE) ||
		(op_ici_attr_set (erp_info.ip_encap_req_ici_ptr, "src_addr", &(erp_info.src_addr)) == OPC_COMPCODE_FAILURE))
		return 0;
	return 1;
	}

void
erp_tx_send (unsigned int dest_v4, unsigned int src_v4, int strm)
	{
	Packet* pk = op_pk_create (64);
	erp_info.dest_addr = erp_v4 (dest_v4);
	erp_info.src_addr = erp_v4 (src_v4);
	op_ici_install (erp_info.ip_encap_req_ici_ptr);
	op_pk_send_forced (pk, strm);
	op_ici_install (OPC_NIL);
	}

void
erp_tx_send_unforced (unsigned int dest_v4, unsigned int src_v4, int strm)
	{
	Packet* pk = op_pk_create (64);
	erp_info.dest_addr = erp_v4 (dest_v4);
	erp_info.src_addr = erp_v4 (src_v4);
	op_ici_install (erp_info.ip_encap_req_ici_ptr);
	op_pk_send (pk, strm);
	op_ici_install (OPC_NIL);
	}

int
erp_rx_read (void* ici, unsigned int* dest_v4, unsigned int* src_v4)
	{
	InetT_Address*	addr_ptr = OPC_NIL;

	if (op_ici_attr_get ((Ici *) ici, "dest_addr", &addr_ptr) == OPC_COMPCODE_FAILURE || addr_ptr == OPC_NIL) return 0;
	*dest_v4 = (unsigned int) addr_ptr->address.ipv4_addr;
	addr_ptr = OPC_NIL;
	if (op_ici_attr_get ((Ici *) ici, "src_addr", &addr_ptr) == OPC_COMPCODE_FAILURE || addr_ptr == OPC_NIL) return 0;
	*src_v4 = (unsigned int) addr_ptr->address.ipv4_addr;
	return 1;
	}

int
erp_set_ptr_roundtrip (void)
	{
	Ici*			ici_ptr;
	InetT_Address	d = erp_v4 (0x0a010203);
	InetT_Address	s = erp_v4 (0x0a010204);
	void*			got = OPC_NIL;
	int				ok = 1;

	ici_ptr = op_ici_create ("inet_encap_req");
	if (ici_ptr == OPC_NIL) return 0;
	if (op_ici_attr_set_ptr (ici_ptr, "dest_addr", &d) == OPC_COMPCODE_FAILURE) ok = 0;
	if (op_ici_attr_set_ptr (ici_ptr, "src_addr", &s) == OPC_COMPCODE_FAILURE) ok = 0;
	if (op_ici_attr_get_ptr (ici_ptr, "dest_addr", &got) == OPC_COMPCODE_FAILURE || got != (void*) &d) ok = 0;
	if (op_ici_attr_get_ptr (ici_ptr, "src_addr", &got) == OPC_COMPCODE_FAILURE || got != (void*) &s) ok = 0;
	if (op_ici_attr_set_ptr (ici_ptr, "src_addr", OPC_NIL) == OPC_COMPCODE_FAILURE) ok = 0;
	got = &s;
	if (op_ici_attr_get_ptr (ici_ptr, "src_addr", &got) == OPC_COMPCODE_FAILURE || got != OPC_NIL) ok = 0;
	op_ici_destroy (ici_ptr);
	return ok;
	}

void
erp_tx_assign (unsigned int dest_v4, unsigned int src_v4)
	{
	erp_info.dest_addr = erp_v4 (dest_v4);
	erp_info.src_addr = erp_v4 (src_v4);
	}

int
erp_tx_same_pointers (void)
	{
	InetT_Address*	d = OPC_NIL;
	InetT_Address*	s = OPC_NIL;

	if (op_ici_attr_get (erp_info.ip_encap_req_ici_ptr, "dest_addr", &d) == OPC_COMPCODE_FAILURE) return 0;
	if (op_ici_attr_get (erp_info.ip_encap_req_ici_ptr, "src_addr", &s) == OPC_COMPCODE_FAILURE) return 0;
	return d == &(erp_info.dest_addr) && s == &(erp_info.src_addr);
	}

int
erp_fresh_src_is_nil (void)
	{
	Ici*			fresh;
	InetT_Address*	s = &(erp_info.src_addr);
	Compcode		rc;

	erp_tx_destroy ();
	fresh = op_ici_create ("inet_encap_req");
	if (fresh == OPC_NIL) return 0;
	rc = op_ici_attr_get (fresh, "src_addr", &s);
	op_ici_destroy (fresh);
	return rc == OPC_COMPCODE_SUCCESS && s == OPC_NIL;
	}

void
erp_tx_destroy (void)
	{
	if (erp_info.ip_encap_req_ici_ptr != OPC_NIL) op_ici_destroy (erp_info.ip_encap_req_ici_ptr);
	erp_info.ip_encap_req_ici_ptr = OPC_NIL;
	}
