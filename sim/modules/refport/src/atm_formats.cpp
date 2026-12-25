// The formats the reference's ATM translator, switch, layer and device models create, declared for
// the product.
// PROVENANCE: the code is ours; every field name, type, size and default is the reference's, read
// from atm/ams_atm_cell.pk.m, atm/ams_neighbor_notify.ic.m, atm/ams_qos.ic.m, atm/ams_atm_handle.ic.m and the files named below of OPNET Modeler
// 14.5 (`strings -n 1`: name, type, size, default, set flag).
//
// `ams_atm_cell` is the reference's and NOT this product's `atm_cell` (sim/modules/atm,
// include/netlab/atm/formats.hpp): the reference carries the 40-bit header as ONE structure field,
// `header fields`, whose struct (AtmT_Cell_Header_Fields, ref/include/ams_pk_support.h:46-64) also
// holds the output port, the three input values and a call reference, beside `payload` and a set
// 384-bit `payload_bits`. Ours names each header field and charges 424 bits by an abstract size.
// The layouts differ, so the reference's is declared under its own name.
//
// `header fields` is a structure field (packet::FieldDef::structure, finding K6), 40 bits, unset:
// the packet holds the model's block, copied by ams_atm_cell_fdstruct_copy and freed by
// op_prg_mem_free (ref/src/ams_pk_support.ex.c:235-262), which charges what the reference charges:
// a fresh cell 384 bits, one with its header set 424. Until 2026-12-24 the block was carried as its
// bytes beside packet::StructRef; it is StructRef now, as `PDU Parameters` of ams_sscop_pdu and the
// signalling formats' structure fields are, whose structs hold lists.
//
// `payload_bits` is an `information` field of 384 bits, set. It is declared as an integer of that
// width (finding K51: packet takes an integer wider than 64 bits, charges the width, holds an int64).
//
// `data ptr` of ams_neighbor_notify is a structure attribute holding a pointer the notifying module
// passes to its neighbours in the same node (ref/src/ams_support_v2.ex.c:494-503). It is declared
// as a 64-bit unsigned integer, the form op_ici_attr_set_ptr already uses (finding K58). The
// neighbours of a module are the modules of its own node, so the pointer never leaves a partition.
//
// The device models' ICIs (atm/atm_conn_ici.ic.m, ams_aal_handle, ams_aal_request,
// ams_if_ici_v2, ams_saal_ici, ams_sscop_ici, ams_traf_src_handle, ams_aal1_parms,
// ams_aal2_parms, ams_aal34_parms, ams_ipif_handle and pnni/pnni_change_ici.ic.m) are read the
// same way. A `structure` attribute holds a pointer the setting module passes to another module
// of its own node, so it is declared as `data ptr` is. `atm_conn_ici` was undeclared here until
// sim/modules/atm's own format of that name was renamed (finding K91). A structure attribute of
// these ICIs with an empty default reads as nil, not as a failure, which is what the reference's
// own code needs: a data VC's `sscop prohandle` is never written, there being no SSCOP on it, and
// ams_aal_disp_v3 ends the run if reading it fails (ref/src/ams_aal_disp_v3.pr.c:919-924). That
// is finding K121, and since 2026-12-25 the rule for every kind: an attribute with an empty
// default reads as 0 or nil with SUCCESS (finding K2, measured). The first
// attribute of each .ic.m is read off its header line, where `strings` joins the two.
//
// Three of their packet formats: atm/ams_aal5_cpcs_pdu.pk.m, ams_sscop_pdu.pk.m and
// ams_atm_dr.pk.m. `payload` of the CPCS PDU is `packet, 0`: the model sets the PDU's size itself.
// `PDU Parameters` of the SSCOP PDU is a structure the model sets with op_pk_fd_set at a size per
// PDU type (ref/src/ams_aal_sscop.pr.c:1383-1385), declared as a structure of its default 56 bits;
// the packet charges the size each PDU sets (packet::Record::resize_at, finding K6).
#include <optional>
#include <vector>

#include "netlab/packet/format.hpp"
#include "netlab/refport/ref_process.hpp"
#include "struct_fields.hpp"

namespace netlab::refport {

packet::Status register_atm_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    using packet::FormatDef;
    FormatDef cell;
    cell.name = "ams_atm_cell";
    // ADAPTED FROM THE REFERENCE: atm/ams_atm_cell.pk.m. Its `payload` is `packet` of declared
    // size 0, not `inherited` (tcp/tcp_seg_v2.pk.m spells that one out; ams_aal5_cpcs_pdu.pk.m's
    // `payload`, below, is the same `0`), so the 384-bit segment the layer puts in it
    // (ref/src/ams_atm_layer_v3.pr.c:1417) charges nothing, and a cell is 40 + 0 + 384 = 424 bits,
    // AMSC_ATM_CELL_SIZE. Declared inherited until 2026-12-25: 808 bits, which the queue manager
    // counts as two cells (ref/src/ams_qm_support.ex.c:581-591) and serves for two 424-bit slots.
    // Finding K124, measured on the reference's kernel by the atm-uni-svc-call capture.
    cell.fields = {FieldDef::structure("header fields", 40), FieldDef::packet_sized("payload", 0),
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
    const auto ptr = [](const char* name) { return FieldDef::uint_(name, 64, 0); };  // finding K121
    const auto num = [](const char* name, std::optional<std::int64_t> init) { return FieldDef::int_(name, 0, init); };
    // OPC_INT_INVALID and OPC_INT_UNDEF (ref/include/opnet.h:402-403).
    constexpr std::int64_t kIntInvalid = -2147483645;
    constexpr std::int64_t kIntUndef = 2147483646;
    std::vector<FormatDef> icis;
    icis.push_back({"atm_conn_ici", {num("primitive", -1), ptr("atm conn handle"), num("payload type", {}),
                                     num("failed port", -1), num("failed link", kIntInvalid)}});
    icis.push_back({"ams_aal_handle",
                    {ptr("aal prohandle"), ptr("sscop prohandle"), num("sscop connection exists", 0), ptr("aal connection info")}});
    icis.push_back({"ams_aal_request", {num("code", -1), ptr("interface ICI"), num("object ID", -1)}});
    icis.push_back({"ams_if_ici_v2",
                    {num("primitive", -1), ptr("upper layer handle"), ptr("lower layer handle"), num("address", -1),
                     num("called party SAP", -1), num("QoS class", -1), num("AAL type", -1), ptr("traffic contract"),
                     num("calling party address", -1), ptr("AAL parameters"), ptr("QoS parameters")}});
    icis.push_back({"ams_saal_ici", {ptr("saal prohandle"), ptr("signal packet")}});
    icis.push_back({"ams_sscop_ici", {ptr("sscop pdu"), ptr("sscop prohandle"), FieldDef::uint_("ptc memptr", 64, 0)}});
    icis.push_back({"ams_traf_src_handle", {num("dest_addr", -1), ptr("session ID")}});
    icis.push_back({"ams_aal1_parms", {num("subtype", 0), FieldDef::real("CBR rate"), num("SDT block size", 0), num("PFC payload size", 47),
                                       num("FEC enable", 0)}});
    icis.push_back({"ams_aal2_parms", {FieldDef::real("max bit rate")}});
    icis.push_back({"ams_aal34_parms", {num("MID range", 1)}});
    icis.push_back({"ams_ipif_handle", {num("dest addr", -1), num("local minor port", -1), num("connection reference", -1)}});
    icis.push_back({"pnni_change_ici", {num("port_id", kIntUndef), num("service_category", kIntUndef)}});
    FormatDef cpcs;
    cpcs.name = "ams_aal5_cpcs_pdu";
    cpcs.fields = {FieldDef::packet_sized("payload", 0), FieldDef::int_("UU", 8, 0), FieldDef::int_("CPI", 8, 0),
                   FieldDef::int_("Length", 16, 0), FieldDef::int_("CRC", 32, 0)};
    cpcs.unset_fields_are_free = true;
    FormatDef sscop;
    sscop.name = "ams_sscop_pdu";
    sscop.fields = {FieldDef::packet("Information"), FieldDef::structure("PDU Parameters", 56),
                    FieldDef::int_("PDU Type", 8, 0)};
    sscop.unset_fields_are_free = true;
    FormatDef dr;
    dr.name = "ams_atm_dr";
    dr.fields = {FieldDef::int_("pk_type", 32, 3), FieldDef::int_("src_addr", 32), FieldDef::int_("dest_addr", 32)};
    for (const char* c : {"cost_class_0", "cost_class_1", "cost_class_2", "cost_class_3", "cost_class_4"}) {
        FieldDef f = FieldDef::real(c, 0.0);
        f.bits = 32;
        dr.fields.push_back(std::move(f));
    }
    dr.fields.push_back(FieldDef::int_("src_node_type", 8));
    dr.unset_fields_are_free = true;
    // The UNI signalling messages (atm/ams_atm_setup_v2.pk.m, ams_atm_call_proceeding.pk.m,
    // ams_atm_connect_v2.pk.m, ams_atm_connect_ack.pk.m, ams_atm_release.pk.m and
    // ams_atm_release_complete.pk.m; their names are the macros of
    // ref/include/ams_atm_interfaces_v3.h:138-148). An `information` field is set and has no
    // default: an integer of its width holding 0 (finding K51 for the 72-bit `connection ID`). An
    // `object id` field is an integer. The structure fields hold the models' blocks. Every
    // integer is the reference's plain `integer`, and holds any value (findings K69, K81).
    const auto information = [](const char* name, unsigned bits) { return FieldDef::int_(name, bits, 0); };
    std::vector<FormatDef> signalling;
    {
        FormatDef d;
        d.name = "ams_atm_setup_v2";
        d.fields = {
            FieldDef::int_("protocol descriminator", 8, 9),
            FieldDef::int_("call reference", 32),
            FieldDef::int_("message type", 16, 5),
            information("message length", 16),
            FieldDef::int_("AAL type", 40),
            FieldDef::structure("user cell rate", 96),
            information("broadband bearer capability", 48),
            FieldDef::int_("called party address", 40),
            FieldDef::int_("called party SAP", 0),
            FieldDef::int_("called party minor port", 0),
            information("connection ID", 72),
            FieldDef::int_("connection ID VPI", 0),
            FieldDef::int_("connection ID VCI", 0),
            FieldDef::int_("QoS class", 48),
            FieldDef::int_("calling party address", 0),
            FieldDef::int_("calling party minor port", 0),
            FieldDef::int_("conn_type", 0, 0),
            FieldDef::structure("route_info", 0),
            information("AAL parameters size", 32),
            FieldDef::structure("AAL parameters", 0),
            FieldDef::structure("QoS parameters", 0),
            FieldDef::int_("call retry count", 0, 0),
            FieldDef::structure("DTL Structure", 0),
            FieldDef::int_("source node objid", 0),
            FieldDef::structure("calling party node ID", 0),
            FieldDef::structure("called party node ID", 0),
            FieldDef::int_("called party soft PVPC", 0, 0),
            FieldDef::int_("called party soft PVCC", 0, 0),
            FieldDef::structure("called party egress port", 0),
        };
        d.unset_fields_are_free = true;
        d.integers_hold_any_value = true;
        d.integer_types_stated = true;
        signalling.push_back(std::move(d));
    }
    {
        FormatDef d;
        d.name = "ams_atm_call_proceeding";
        d.fields = {
            FieldDef::int_("protocol descriminator", 8, 9),
            FieldDef::int_("call reference", 32),
            FieldDef::int_("message type", 16, 2),
            information("message length", 16),
            information("connection ID", 72),
            FieldDef::int_("connection ID VPI", 0),
            FieldDef::int_("connection ID VCI", 0),
            FieldDef::int_("call retry count", 0, 0),
            FieldDef::int_("conn_type", 0, 0),
        };
        d.unset_fields_are_free = true;
        d.integers_hold_any_value = true;
        d.integer_types_stated = true;
        signalling.push_back(std::move(d));
    }
    {
        FormatDef d;
        d.name = "ams_atm_connect_v2";
        d.fields = {
            FieldDef::int_("protocol descriminator", 8, 9),
            FieldDef::int_("call reference", 32),
            FieldDef::int_("message type", 16, 7),
            information("message length", 16),
            information("connection ID", 72),
            FieldDef::int_("connection ID VPI", 0),
            FieldDef::int_("connection ID VCI", 0),
            FieldDef::structure("traffic contract", 0),
            FieldDef::int_("call retry count", 0, 0),
            FieldDef::int_("conn_type", 0, 0),
            FieldDef::int_("dest node objid", 0, 0),
        };
        d.unset_fields_are_free = true;
        d.integers_hold_any_value = true;
        d.integer_types_stated = true;
        signalling.push_back(std::move(d));
    }
    {
        FormatDef d;
        d.name = "ams_atm_connect_ack";
        d.fields = {
            FieldDef::int_("protocol descriminator", 8, 9),
            FieldDef::int_("call reference", 32),
            FieldDef::int_("message type", 16, 14),
            information("message length", 16),
            FieldDef::int_("call retry count", 0, 0),
        };
        d.unset_fields_are_free = true;
        d.integers_hold_any_value = true;
        d.integer_types_stated = true;
        signalling.push_back(std::move(d));
    }
    {
        FormatDef d;
        d.name = "ams_atm_release";
        d.fields = {
            FieldDef::int_("protocol descriminator", 8, 9),
            FieldDef::int_("call reference", 32),
            FieldDef::int_("message type", 16, 77),
            information("message length", 16),
            FieldDef::int_("cause", 48),
            FieldDef::int_("call retry count", 0, 0),
        };
        d.unset_fields_are_free = true;
        d.integers_hold_any_value = true;
        d.integer_types_stated = true;
        signalling.push_back(std::move(d));
    }
    {
        FormatDef d;
        d.name = "ams_atm_release_complete";
        d.fields = {
            FieldDef::int_("protocol descriminator", 8, 9),
            FieldDef::int_("call reference", 32),
            FieldDef::int_("message type", 16, 90),
            information("message length", 16),
            FieldDef::int_("cause", 32),
            FieldDef::structure("crankback IE", 48),
            FieldDef::int_("call retry count", 0, 0),
        };
        d.unset_fields_are_free = true;
        d.integers_hold_any_value = true;
        d.integer_types_stated = true;
        signalling.push_back(std::move(d));
    }
    packet::Status first;
    for (FormatDef& d : icis)
        if (auto r = reg.add_shared(std::move(d)); !r && first) first = std::unexpected(r.error());
    for (FormatDef* d : {&cell, &notify, &qos, &handle, &cpcs, &sscop, &dr})
        if (auto r = reg.add_shared(std::move(*d)); !r && first) first = std::unexpected(r.error());
    for (FormatDef& d : signalling)
        if (auto r = reg.add_shared(std::move(d)); !r && first) first = std::unexpected(r.error());
    return first;
}

}  // namespace netlab::refport
