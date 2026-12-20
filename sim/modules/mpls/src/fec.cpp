#include "netlab/mpls/fec.hpp"

#include <format>

namespace netlab::mpls {

std::string_view to_string(LabelOperation op) {
    switch (op) {
        case LabelOperation::Label_Operation_Push: return "push";
        case LabelOperation::Label_Operation_Pop: return "pop";
        case LabelOperation::Label_Operation_Swap: return "swap";
    }
    return "?";
}

std::string_view to_string(TcAction a) {
    switch (a) {
        case TcAction::MplsC_TC_Action_Discard: return "discard";
        case TcAction::MplsC_TC_Action_Shape: return "shape";
        case TcAction::MplsC_TC_Action_Transmit: return "transmit";
        case TcAction::MplsC_TC_Action_Transmit_Remarked: return "transmit remarked";
    }
    return "?";
}

std::string fec_compute(std::int32_t tos, std::int32_t protocol, const std::optional<AddressRange>& src,
                        const std::optional<AddressRange>& dest, std::int32_t src_port, std::int32_t dest_port,
                        std::int32_t in_iface) {
    const std::uint32_t s = src ? src->address.value() : Unspecified_Address;
    const std::uint32_t d = dest ? dest->address.value() : Unspecified_Address;
    return std::format("{}#{}#{}#{}#{}#{}#{}", tos, protocol, s, d, src_port, dest_port, in_iface);
}

std::string fec_compute(const FecInfo& f) {
    return fec_compute(f.tos, f.protocol, f.src_range, f.dest_range, f.src_port, f.dest_port, f.in_iface);
}

FecInfo fec_info_create(std::int32_t tos, std::int32_t protocol, const std::optional<AddressRange>& src,
                        const std::optional<AddressRange>& dest, std::int32_t src_port, std::int32_t dest_port,
                        std::int32_t in_iface) {
    FecInfo f;
    f.tos = tos;
    f.protocol = protocol;
    f.src_range = src;
    f.dest_range = dest;
    f.src_port = src_port;
    f.dest_port = dest_port;
    f.in_iface = in_iface;
    f.fec_name = fec_compute(f);
    return f;
}

std::string fec_from_ip_dest(netaddr::Ipv4Address dest) { return dest.to_string(); }

TrafficTrunk traffic_trunk_info_create(std::string trunk_name, std::int32_t traffic_class, double mbr, double abr,
                                       double mbs, TcAction action, std::int32_t remark_value) {
    TrafficTrunk t;
    t.trunk_name = std::move(trunk_name);
    t.traffic_class = traffic_class;
    t.profile.max_bit_rate = mbr;
    t.profile.avg_bit_rate = abr;
    t.profile.max_burst_size = mbs;
    t.profile.peak_burst_size = mbs;
    t.policy.action = action;
    t.policy.remark_value = remark_value;
    return t;
}

// Adapted from `mpls/mpls_support.ex.c:213-234`, `mpls_support_traffic_trunk_activate`. That
// function allocates the instance and associates the characteristics, and the comment "Initialize
// the other members of this TT" is followed by NO CODE, so every other member keeps the value the
// allocator left: `op_prg_mem_alloc` returns zeroed memory, which the extraction states of its own
// API at `utilities/oms/oms_basetraf.ex.c:268` and depends on functionally three lines later. Both
// buckets therefore start EMPTY and `last_update_time` starts at zero rather than at the
// activation instant, so a trunk's first packet is charged against `avg_bit_rate * t`, capped by
// the burst size, measured from the start of the run and not from activation (finding M14(a)).
// `now` is accepted and ignored: the reference's function takes no time argument at all.
TrunkInstance traffic_trunk_activate(const TrafficTrunk& trunk, SimTime) {
    TrunkInstance i;
    i.trunk = trunk;
    i.last_packet_time = SimTime{};
    i.last_update_time = SimTime{};
    i.bucket_size = 0.0;
    i.peak_bucket_size = 0.0;
    // Zero too, not the trunk's own class: nothing but `traffic_trunk_ptr` is written. Every read
    // of it is preceded by a conformance check that sets it, so this one is not observable.
    i.pkt_traffic_class = 0;
    return i;
}

TcAction traffic_conformance_check(TrunkInstance& inst, std::uint64_t size_bits, SimTime now) {
    const TrafficProfile& prof = inst.trunk.profile;
    const PolicyAction& pol = inst.trunk.policy;
    const double dt = (now - inst.last_update_time).seconds();
    const double size = static_cast<double>(size_bits);

    inst.bucket_size += prof.avg_bit_rate * dt;
    inst.peak_bucket_size += prof.max_bit_rate * dt;
    if (inst.bucket_size > prof.max_burst_size) inst.bucket_size = prof.max_burst_size;
    if (inst.peak_bucket_size > prof.peak_burst_size) inst.peak_bucket_size = prof.peak_burst_size;
    // Advanced on every packet, conforming or not.
    inst.last_update_time = now;

    if (size <= inst.peak_bucket_size && size <= inst.bucket_size) {
        inst.bucket_size -= size;
        inst.peak_bucket_size -= size;
        inst.last_packet_time = now;
        inst.pkt_traffic_class = inst.trunk.traffic_class;
        return TcAction::MplsC_TC_Action_Transmit;
    }
    if (pol.action == TcAction::MplsC_TC_Action_Transmit_Remarked && pol.remark_value != MplsC_Default_Remark_Value) {
        inst.pkt_traffic_class = pol.remark_value;
    } else {
        inst.pkt_traffic_class = inst.trunk.traffic_class;
    }
    return pol.action;
}

}  // namespace netlab::mpls
