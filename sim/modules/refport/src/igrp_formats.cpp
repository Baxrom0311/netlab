// The packet format and the ICI format the reference's igrp creates, declared for the product.
// PROVENANCE: the code is ours; every field name, type, size, default and set flag is the
// reference's, read from igrp/igrp_message.pk.m and igrp/igrp_timer.ic.m of OPNET Modeler 14.5
// (the layout src/fddi_formats.cpp describes):
//   igrp_message  command              integer      4  no default  unset
//                 header               information  92            set
//                 routing information  structure    0  no default  unset
//   igrp_timer    dest_index  integer  -1
//                 route_index integer  -1
// igrp creates the packet at ref/src/igrp.pr.c:1193 and the ICI at :2060, :2108, :2126 and four
// sites more.
//
// What is ours, stated rather than hidden:
//   * `routing information` holds an IgrpT_Rte_Update_Set (ref/include/igrp.h:150-168): a count
//     and an array the model allocates, with its own copy and destroy procedures, which the
//     model hands to op_pk_nfd_set (:1378, :1427). It is a structure field (packet::FieldKind::
//     Struct, finding K6), as the reference's is: the packet owns the block from the set on,
//     op_pk_copy deep-copies it with the model's copy procedure, the get hands it back to the model
//     and empties the field, and the model frees it with its destroy procedure (:2297-2322). Of
//     declared size 0, as the reference's: igrp sizes the packet itself with op_pk_bulk_size_set
//     (:1383, :1432).
//   * `header` is `information` of 92 bits with no value: an integer here, 0 and set from creation,
//     that nothing reads -- a width that is not a whole number of bytes cannot be a bytes field --
//     as tr_formats.cpp does for ethernet's `preamble`.
#include "netlab/packet/format.hpp"
#include "netlab/refport/ref_process.hpp"

namespace netlab::refport {

packet::Status register_igrp_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    using packet::FormatDef;
    packet::Status first;
    if (!reg.find("igrp_message")) {
        FormatDef msg;
        msg.name = "igrp_message";
        FieldDef header = FieldDef::int_("header", 92, 0);
        msg.fields = {FieldDef::int_("command", 4), header, FieldDef::structure("routing information", 0)};
        if (auto r = reg.add_shared(std::move(msg)); !r) first = std::unexpected(r.error());
    }
    if (!reg.find("igrp_timer")) {
        FormatDef timer;
        timer.name = "igrp_timer";
        timer.fields = {FieldDef::int_("dest_index", 0, -1), FieldDef::int_("route_index", 0, -1)};
        if (auto r = reg.add_shared(std::move(timer)); !r && first) first = std::unexpected(r.error());
    }
    return first;
}

}  // namespace netlab::refport
