// The three formats the reference's FDDI MAC creates, declared for the product.
// PROVENANCE: the code is ours; every field name, type, size, default and set flag is the
// reference's, read from fddi/fddi_mac_fr.pk.m, fddi/fddi_mac_tk.pk.m and fddi/fddi_mac_ind.ic.m
// of OPNET Modeler 14.5. In a .pk.m each field is a run of length-prefixed strings -- name,
// type, encoding, size -- then EITHER a length-prefixed default OR the word FFFFFFFF where the
// field declares none, then `set` or `unset`. The values are data, reproduced as they stand.
//
// They live with the ported model that creates them, as the token-ring three do
// (src/tr_formats.cpp): ref/src/fddi_mac_v4.pr.c:1448 and :3125 the frame, :2233 and :2382 the
// token, :4127 the indication to the layer above.
//
// What is ours, stated rather than hidden:
//   * `information` fields (sfs, fcs_efs, efs) carry no value in the reference, only a size, and
//     are `set` from creation. They are bytes fields here that start set, so they are charged.
//   * `type` of fddi_mac_fr is `integer, 0 bits, set` with NO default (FFFFFFFF). It starts set
//     with 0 here. The MAC writes it before anything reads it (:1454, :3138), so the 0 is never
//     observed through this model.
//   * `tag` is a structure field of 80 bits, declared as 80 bits of bytes for the reason
//     src/tr_formats.cpp gives.
// Both packet formats charge only set fields (finding K73's rule, FormatDef::unset_fields_are_free):
// a fresh token is sfs 72 + efs 8 = 80 bits and 88 once `fc` is written, which is the 88e-8 s at
// 1e8 bit/s the model itself names FDDIC_TOKEN_TX_TIME (ref/src/fddi_mac_v4.pr.c:89); a fresh
// frame is sfs 72 + fcs_efs 48 = 120. The frame's 120 is MEASURED (2026-12-23, the "made" line
// of sim/tools/opnet/probes/k81-field-width/run.txt), as are its 136, 152 and 160 once src_addr,
// dest_addr and fc are written; the token's 80 and 88 are read from the file, and the 88
// agreeing with the model's own constant is the only check there is.
// All three hold an integer wider than its field whole, as the reference's kernel does (finding
// K81, FormatDef::integers_hold_any_value; measured by the same probe on fddi_mac_fr): a bridge
// port's frame carries the bridge identifier, priority in the top 16 bits, in 16-bit src_addr.
#include "netlab/packet/format.hpp"
#include "netlab/refport/ref_process.hpp"

namespace netlab::refport {

packet::Status register_fddi_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    using packet::FormatDef;
    const auto information = [](const char* name, unsigned bits) {
        FieldDef d = FieldDef::bytes(name, bits);
        d.initially_set = true;
        return d;
    };
    FormatDef fr;
    fr.name = "fddi_mac_fr";
    fr.fields = {information("sfs", 72),
                 FieldDef::int_("fc", 8),
                 FieldDef::int64_("src_addr", 16),
                 FieldDef::int64_("dest_addr", 16),
                 FieldDef::packet("data"),
                 FieldDef::int_("svc_class", 0),
                 FieldDef::int_("pri", 0),
                 FieldDef::int_("tk_class", 0),
                 FieldDef::int_("type", 0, 0),
                 information("fcs_efs", 48),
                 FieldDef::int_("last_sent_MAC_ID", 0),
                 FieldDef::bytes("tag", 80)};
    fr.unset_fields_are_free = true;
    FormatDef tk;
    tk.name = "fddi_mac_tk";
    tk.fields = {information("sfs", 72),          FieldDef::int_("fc", 8),
                 FieldDef::int_("class", 0),      FieldDef::int_("res_station", 0),
                 information("efs", 8),           FieldDef::int64_("src_addr", 0, -98)};
    tk.unset_fields_are_free = true;
    FormatDef ind;
    ind.name = "fddi_mac_ind";
    ind.fields = {FieldDef::int_("src_addr", 0, 0), FieldDef::int_("dest_addr", 0, 0),
                  FieldDef::int_("protocol_type", 0, -1), FieldDef::int_("vlan_id", 0, 0)};
    packet::Status first;
    for (FormatDef* d : {&fr, &tk, &ind}) d->integers_hold_any_value = true;
    for (FormatDef* d : {&fr, &tk, &ind})
        if (auto r = reg.add_shared(std::move(*d)); !r && first) first = std::unexpected(r.error());
    return first;
}

}  // namespace netlab::refport
