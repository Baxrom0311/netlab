/* ref_ip_rte_view.h -- the seam between src/ref_ip_support.cpp (C++, reads our IP) and
 * src/ref_ip_rte_view.c (C, builds the reference-layout view). PROVENANCE: ours.
 *
 * Plain C types only, so that C++ can include it without reaching vos.h. Objid is the reference's
 * (opnet.h, which both sides include first).
 */
#ifndef NETLAB_REF_IP_RTE_VIEW_H
#define NETLAB_REF_IP_RTE_VIEW_H

#ifdef __cplusplus
extern "C" {
#endif

struct IpT_Rte_Module_Data;

/* One row of our interface table (sim/modules/ip/include/netlab/ip/iface.hpp, Iface). */
typedef struct NetlabRefIpRteRow
	{
	unsigned int	address;		/* the primary address, host order; meaningless without has_address */
	int				prefix_length;	/* the primary range's prefix length */
	int				has_address;	/* 0 for "No IP Address" */
	int				addr_index;		/* the row of `Interface Information`, our addr_index */
	int				out_strm;		/* IP's output stream to the interface, or -1 */
	int				in_strm;		/* IP's input stream from the interface, or -1 */
	Objid			link_objid;		/* the link the interface's transmitter feeds, or OPC_OBJID_INVALID */
	double			link_bandwidth;	/* bits/s, 0 when unknown */
	int				status;			/* IfaceStatus, whose order is IpT_Interface_Status's */
	int				link_up;
	} NetlabRefIpRteRow;

struct IpT_Rte_Module_Data* netlab_ref_ip_rte_view_create (Objid node_objid, Objid module_objid,
	int num_rows, const NetlabRefIpRteRow* rows);
void netlab_ref_ip_rte_view_destroy (struct IpT_Rte_Module_Data* iprmd_ptr);
/* The view of the node's IP module data, built the first time the node is asked about in a run and
 * kept for the run; OPC_NIL for a node with no IP, or whose IP has no interface table yet
 * (src/ref_ip_support.cpp). */
struct IpT_Rte_Module_Data* netlab_ref_ip_rte_view_get (Objid node_objid);

#ifdef __cplusplus
}
#endif

#endif
