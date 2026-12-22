// The formats the reference's ATM translator, switch and layer create, declared for the product.
// PROVENANCE: the code is ours; every field name, type, size and default is the reference's, read
// from atm/ams_atm_cell.pk.m, atm/ams_neighbor_notify.ic.m, atm/ams_qos.ic.m and atm/ams_atm_handle.ic.m of OPNET Modeler
// 14.5 (`strings -n 1`: name, type, size, default, set flag).
//
// `ams_atm_cell` is the reference's and NOT this product's `atm_cell` (sim/modules/atm,
// include/netlab/atm/formats.hpp): the reference carries the 40-bit header as ONE structure field,
// `header fields`, whose struct (AtmT_Cell_Header_Fields, ref/include/ams_pk_support.h:46-64) also
// holds the output port, the three input values and a call reference, beside `payload` and a set
// 384-bit `payload_bits`. Ours names each header field and charges 424 bits by an abstract size.
// The layouts differ, so the reference's is declared under its own name.
//
// The struct is plain data: ten ints, copied by ams_atm_cell_fdstruct_copy with op_prg_mem_copy
// and freed by op_prg_mem_free (ref/src/ams_pk_support.ex.c:235-262). So it is CARRIED as its
// bytes (src/struct_fields.hpp), and `header fields` is declared as 40 bits of bytes, unset, which
// charges what the reference charges: a fresh cell 384 bits, one with its header set 424.
//
// `payload_bits` is an `information` field of 384 bits, set. It is declared as an integer of that
// width (finding K51: packet takes an integer wider than 64 bits, charges the width, holds an int64).
//
// `data ptr` of ams_neighbor_notify is a structure attribute holding a pointer the notifying module
// passes to its neighbours in the same node (ref/src/ams_support_v2.ex.c:494-503). It is declared
// as a 64-bit unsigned integer, the form op_ici_attr_set_ptr already uses (finding K58). The
// neighbours of a module are the modules of its own node, so the pointer never leaves a partition.
//
// `atm_conn_ici` (atm/atm_conn_ici.ic.m: primitive, atm conn handle, payload type, failed port,
// failed link) is NOT declared here. sim/modules/atm owns a format of that name with a different
// layout (conn_id, vpi, vci, category, clp, port), and one registry cannot hold both. Finding K91.
#include "netlab/packet/format.hpp"
#include "netlab/refport/ref_process.hpp"
#include "struct_fields.hpp"

namespace netlab::refport {

namespace {
// sizeof (AtmT_Cell_Header_Fields): ten ints (ref/include/ams_pk_support.h:46-64).
constexpr std::size_t kCellHeaderStructBytes = 10 * sizeof(int);
}  // namespace

packet::Status register_atm_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    using packet::FormatDef;
    FormatDef cell;
    cell.name = "ams_atm_cell";
    cell.fields = {FieldDef::structure_("header fields", 40), FieldDef::packet("payload"),
                   FieldDef::int_("payload_bits", 384, 0)};
    cell.unset_fields_are_free = true;
    FormatDef notify;
    notify.name = "ams_neighbor_notify";
    notify.fields = {FieldDef::int_("module type", 0, -1), FieldDef::int_("reference count", 0, -1),
                     FieldDef::uint_("data ptr", 64)};
    FormatDef qos;
    qos.name = "ams_qos";
    qos.fields = {FieldDef::real("arrival_time", 0.0), FieldDef::real("virtual_arrival_time", 0.0)};
    // atm/ams_atm_handle.ic.m: `call desc pointer` and `AAL prohandle` are structures, held as
    // pointers the way `data ptr` is; `Payload Type` an integer, default 0.
    FormatDef handle;
    handle.name = "ams_atm_handle";
    handle.fields = {FieldDef::uint_("call desc pointer", 64), FieldDef::uint_("AAL prohandle", 64),
                     FieldDef::int_("Payload Type", 0, 0)};
    register_pk_carried_struct("ams_atm_cell", "header fields", kCellHeaderStructBytes);
    packet::Status first;
    for (FormatDef* d : {&cell, &notify, &qos, &handle})
        if (auto r = reg.add_shared(std::move(*d)); !r && first) first = std::unexpected(r.error());
    return first;
}

}  // namespace netlab::refport
