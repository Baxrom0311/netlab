// The three formats the reference's token-ring MAC creates, declared for the product.
// PROVENANCE: the code is ours; every field name, type, size and default is the reference's, read
// from tr/tr_mac_tk.pk.m, tr/tr_mac_fr.pk.m and tr/tr_mac_ind.ic.m of OPNET Modeler 14.5
// (`strings -n 1`: name, type, size, default, set flag). The values are data, reproduced as they
// stand there; nothing here is chosen by us except the two notes below.
//
// No module of this product is a token-ring module, so the formats live with the ported model
// that creates them: ref/src/tr_mac_op_v2.pr.c:2276 the token, :2706 the indication to the LLC,
// and the frame its child tr_llc_interface_v2 creates (ref/src/tr_llc_interface_v2.pr.c:594).
//
// Two things are ours and are stated rather than hidden:
//   * `type` of tr_mac_fr is an integer of 168 bits. It is declared as that (finding K51: packet
//     takes a signed integer wider than 64 bits, charges the width and holds an int64).
//   * `tag` of tr_mac_fr is a structure field of 80 bits in the reference. This product has no
//     structure field kind; it is declared as 80 bits of bytes, which charges what the reference
//     charges. A reference procedure that reads the structure back through op_pk_nfd_get will
//     have to cross the same seam every other structure field does (src/struct_fields.cpp).
#include "netlab/packet/format.hpp"
#include "netlab/refport/ref_process.hpp"

namespace netlab::refport {

packet::Status register_tr_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    using packet::FormatDef;
    FormatDef tk;
    tk.name = "tr_mac_tk";
    tk.fields = {FieldDef::int_("priority", 0, 0), FieldDef::int_("reserve", 0, 0), FieldDef::int_("type", 24, 0),
                 FieldDef::int64_("src_addr", 0, -98)};
    FormatDef fr;
    fr.name = "tr_mac_fr";
    fr.fields = {FieldDef::int_("priority", 0, 0),      FieldDef::int_("reserve", 0, 0),
                 FieldDef::int64_("dest_addr", 0, 0),   FieldDef::int64_("src_addr", 0, 0),
                 FieldDef::int_("protocol_type", 0, 0), FieldDef::packet("data"),
                 FieldDef::int_("type", 168, 1),        FieldDef::int_("last_sent_MAC_ID", 0),
                 FieldDef::bytes("tag", 80)};
    // Both carry the reference files' set/unset tokens, so both weigh what the reference's do
    // (finding K73): a fresh token 24 bits, a fresh frame 168 -- measured, NLTRmk.em.c -- where the
    // frame weighed 248 here while its unset `tag` was charged.
    tk.unset_fields_are_free = true;
    fr.unset_fields_are_free = true;
    FormatDef ind;
    ind.name = "tr_mac_ind";
    ind.fields = {FieldDef::int_("src_addr", 0, 0), FieldDef::int_("dest_addr", 0, 0),
                  FieldDef::int_("protocol_type", 0, -1), FieldDef::int_("vlan_id", 0, 0)};
    // Every one is attempted and the first refusal returned, as register_ref_models does: a
    // caller that stops at the first would leave the others undeclared and say nothing.
    packet::Status first;
    // An integer wider than its field is held whole, which is the reference KERNEL's rule (finding
    // K81, measured on fddi_mac_fr; FormatDef::integers_hold_any_value). Every sized integer here
    // is 24 or 168 bits, so nothing a token-ring model writes was refused before either.
    for (FormatDef* d : {&tk, &fr, &ind}) d->integers_hold_any_value = true;
    for (FormatDef* d : {&tk, &fr, &ind})
        if (auto r = reg.add_shared(std::move(*d)); !r && first) first = std::unexpected(r.error());
    return first;
}

// ethcoax/ethernet.pk.m, the frame ethcoax/eth_mac_v2 builds (ref/src/eth_mac_v2.pr.c:478). Seven
// fields, each with the file's own size and set/unset token:
//   preamble          information  64  set      (a field that has a size and no value; an integer
//                                                here, which nothing reads)
//   dst_addr          integer (64 bit)  48  set, default -1
//   src_addr          integer (64 bit)  48  set, default -1
//   type              integer  16  set
//   data              packet   inherited  unset
//   fcs               integer  32  set
//   last_sent_MAC_ID  integer   0  unset
// A fresh frame is 64 + 48 + 48 + 16 + 32 = 208 bits, and the model pads to 576 (:553-563).
packet::Status register_ethcoax_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    using packet::FormatDef;
    FormatDef fr;
    fr.name = "ethernet";
    fr.fields = {FieldDef::int_("preamble", 64, 0),     FieldDef::int64_("dst_addr", 48, -1),
                 FieldDef::int64_("src_addr", 48, -1),  FieldDef::int_("type", 16, 0),
                 FieldDef::packet("data"),              FieldDef::int_("fcs", 32, 0),
                 FieldDef::int_("last_sent_MAC_ID", 0)};
    fr.unset_fields_are_free = true;
    packet::Status first;
    if (auto r = reg.add_shared(std::move(fr)); !r) first = std::unexpected(r.error());
    if (!reg.find("eth_mac_ind")) {
        // ethernet/eth_mac_ind.ic.m: dest_addr -1, src_addr -1, protocol_type 0, vlan_id 0.
        FormatDef ind;
        ind.name = "eth_mac_ind";
        ind.fields = {FieldDef::int_("dest_addr", 0, -1), FieldDef::int_("src_addr", 0, -1),
                      FieldDef::int_("protocol_type", 0, 0), FieldDef::int_("vlan_id", 0, 0)};
        if (auto r = reg.add_shared(std::move(ind)); !r && first) first = std::unexpected(r.error());
    }
    return first;
}

}  // namespace netlab::refport
