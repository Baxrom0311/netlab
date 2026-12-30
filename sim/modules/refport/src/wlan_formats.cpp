// The four packet formats the reference's WLAN MACs create, declared for the product.
// PROVENANCE: the code is ours; every field name, type, size, default and set flag is the
// reference's, read with `strings -n 1` from wireless_lan/wlan_mac.pk.m, wlan_control.pk.m,
// wlan_beacon_body.pk.m and wlan_action_mmpdu_body.pk.m of OPNET Modeler 14.5 the way
// src/fddi_formats.cpp describes (name, comment lines, type, encoding, size, default or none,
// set flag). Field names are the ones wireless_lan/wlan_support.ex.c:37-58 looks up with
// op_pk_name_to_index; the last two of wlan_mac and wlan_control, which nothing looks up by name,
// are read from the files.
//
// Callers: wlan_mac.pr.c:2932 and wlan_mac_hcf.pr.c create `wlan_mac` and set its `Wlan Header`
// structure with op_pk_fd_set_ptr (:3074); `wlan_control` carries its own header and, in the HCF
// model, the block-ack structure; the beacon and action bodies are one structure field each.
//
// What is ours, stated rather than hidden:
//   * `Type` declares no default (the file has no default token before `set`); it starts set,
//     holding 0, as fddi_mac_fr's `type` does here. The MACs write it before anything reads it.
//   * `information` fields carry no value in the reference, only a size, and are `set` from
//     creation. They are fields here that start set, so they are charged: bytes where the size is
//     whole octets (FCS, 32), an unsigned field where it is not (the PLCP overhead, 57).
//   * wlan_action_mmpdu_body's two integers (16 and 4 bits) each declare a default of 0 and
//     `set`. Until 2026-12-30 they were declared unset here, from a `strings` reading that took
//     the default for a second token; sim/tools/opnet/pk_reference_fields.tsv is a parse of the
//     file (finding K146). wlan_mac_hcf.pr.c:2920-2921 writes both straight after the create, so
//     no packet of the model weighed differently for it.
// The formats charge only set fields (finding K73's rule, FormatDef::unset_fields_are_free) and
// hold an integer wider than its field whole (finding K81): both are what the reference's kernel
// does with fddi_mac_fr, measured; for wlan_mac the fresh size and the size once `Wlan Header`
// is set are measured by sim/tools/opnet/probes/k6-struct-fields (run.txt, lines F and S1).
#include "netlab/packet/format.hpp"
#include "netlab/refport/ref_process.hpp"

namespace netlab::refport {

packet::Status register_wlan_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    using packet::FormatDef;
    // A bytes field must be whole octets, and the PLCP overhead is 57 bits; an information field
    // holds no value, so it is an unsigned field of its width here, which charges the same.
    const auto information = [](const char* name, unsigned bits) {
        FieldDef d = bits % 8 == 0 ? FieldDef::bytes(name, bits) : FieldDef::uint_(name, bits);
        d.initially_set = true;
        return d;
    };
    const auto set_int = [](const char* name, unsigned bits) {
        FieldDef d = FieldDef::int_(name, bits);
        d.initially_set = true;
        return d;
    };
    FormatDef data;
    data.name = "wlan_mac";
    data.fields = {information("PLCP_Preamble_and_Header", 57),
                   set_int("Type", 6),
                   FieldDef::structure("Wlan Header", 186),
                   FieldDef::structure("QoS Control", 16),
                   FieldDef::packet("Frame Body"),
                   information("FCS", 32),
                   FieldDef::int_("Accept", 0, 1),
                   FieldDef::int_("Data Packet ID", 0),
                   FieldDef::real_pseudo("Tx Data Rate", 1000000.0),
                   FieldDef::int_("PHY Info", 0, 1)};
    FormatDef cntl;
    cntl.name = "wlan_control";
    cntl.fields = {information("PLCP_Preamble_and_Header", 57),
                   set_int("Type", 6),
                   FieldDef::structure("Wlan Header", 74),
                   FieldDef::structure("Block_ACK_Fields", 32),
                   information("FCS", 32),
                   FieldDef::int_("Accept", 0, 1),
                   FieldDef::real_pseudo("Tx Data Rate", 1000000.0),
                   FieldDef::int_("PHY Info", 0, 1)};
    FormatDef beacon;
    beacon.name = "wlan_beacon_body";
    beacon.fields = {FieldDef::structure("Beacon Body", 192)};
    FormatDef action;
    action.name = "wlan_action_mmpdu_body";
    action.fields = {FieldDef::int_("Category and Action", 16, 0), FieldDef::int_("TID", 4, 0),
                     FieldDef::structure("Action Specific Fields", 0)};
    packet::Status first;
    for (FormatDef* d : {&data, &cntl, &beacon, &action}) {
        d->unset_fields_are_free = true;
        d->integers_hold_any_value = true;
    }
    for (FormatDef* d : {&data, &cntl, &beacon, &action})
        if (auto r = reg.add_shared(std::move(*d)); !r && first) first = std::unexpected(r.error());
    return first;
}

}  // namespace netlab::refport
