/* p_objid_type.h -- the reference's standalone Objid typedef, RECONSTRUCTED.
 *
 * PROVENANCE: ours, not copied. It is not a prg header and it is not design tooling; it is the
 * kernel's object-id type on its own, and the installation does not ship it either. What it holds
 * is stated by the reference itself: include/nato.h:18-19 is the only file that includes it and
 * the line above the include reads "Include for the definition of Objid."
 *
 * Measured, it sits on the include path of 367 of the 555 reference sources, second only to the
 * prg headers, which is why it is here rather than left for later.
 *
 * It is a separate header in the reference because the design and import tools need Objid without
 * the simulation kernel. Here Objid is already opnet.h's, so this header forwards to it rather
 * than declaring the type twice: a second typedef would be legal C11 but would mean two places to
 * change.
 */

#ifndef NETLAB_P_OBJID_TYPE_H_INCL_
#define NETLAB_P_OBJID_TYPE_H_INCL_

#include <opnet.h>

#endif /* NETLAB_P_OBJID_TYPE_H_INCL_ */
