/* See k240_ip_addr_abort_probe.h. PROVENANCE: ours. */

#include <opnet.h>
#include <ip_addr_v4.h>

#include "k240_ip_addr_abort_probe.h"

void
nlk240_inet_address_create_bad_family (void)
	{
	InetT_Address	addr;

	addr = inet_address_create ("10.0.0.1", InetC_Addr_Family_Invalid);
	(void) addr;
	}
