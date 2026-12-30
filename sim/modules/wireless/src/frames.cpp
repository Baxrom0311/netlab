#include "netlab/wireless/frames.hpp"

#include <cmath>
#include <string>

namespace netlab::wireless {

using packet::FieldDef;
using packet::FormatDef;

std::string_view to_string(FrameType t) {
    switch (t) {
        case FrameType::Beacon: return "beacon";
        case FrameType::Action: return "action";
        case FrameType::Rts: return "rts";
        case FrameType::Cts: return "cts";
        case FrameType::Ack: return "ack";
        case FrameType::Data: return "data";
        case FrameType::None: return "none";
    }
    return "unknown";
}

bool is_control(FrameType t) {
    return t == FrameType::Rts || t == FrameType::Cts || t == FrameType::Ack;
}

bool is_management(FrameType t) { return t == FrameType::Beacon || t == FrameType::Action; }

FormatDef wlan_mac_format() {
    FormatDef d;
    d.name = std::string(fmt_name::kWlanMac);
    d.fields = {
        FieldDef::uint_(std::string(fd::kPlcp), 57),
        FieldDef::uint_(std::string(fd::kType), 6),
        // The 186-bit MAC header, field by field.
        FieldDef::uint_(std::string(fd::kProtocolVersion), 2),
        FieldDef::uint_(std::string(fd::kToDs), 1),
        FieldDef::uint_(std::string(fd::kFromDs), 1),
        FieldDef::uint_(std::string(fd::kMoreFrag), 1),
        FieldDef::uint_(std::string(fd::kRetry), 1),
        FieldDef::uint_(std::string(fd::kPwrMgt), 1),
        FieldDef::uint_(std::string(fd::kMoreData), 1),
        FieldDef::uint_(std::string(fd::kWep), 1),
        FieldDef::uint_(std::string(fd::kOrder), 1),
        // MEASURED (finding W6): the duration carries a RAW TIME, in seconds, not a quantised
        // one. The reference declares it `double duration;` inside the header structure
        // (`include/wlan_support.h:344` for data, `:365` for control) and its packet format
        // declares the whole structure as a single `Wlan Header` field, so the 16 bits are the
        // standard's wire width and nothing constrains the value. This module decomposes that
        // structure into named fields, so the width is kept and the field is a double: a Double
        // field is not range-checked against its declared width, which is exactly the
        // relationship the reference has between the two.
        FieldDef{std::string(fd::kDuration), packet::FieldKind::Double, 16, {}},
        FieldDef::int_(std::string(fd::kAddress1), 48),
        FieldDef::int_(std::string(fd::kAddress2), 48),
        FieldDef::int_(std::string(fd::kAddress3), 48),
        FieldDef::uint_(std::string(fd::kSequenceControl), 16),
        FieldDef::uint_(std::string(fd::kFcs), 32),
        // Beacon body components (present only in a beacon; they cost nothing when unset
        // because the frame's charged size is set explicitly).
        FieldDef::real(std::string(fd::kBeaconTimestamp)),
        FieldDef::real(std::string(fd::kBeaconInterval)),
        // Simulation-only bookkeeping, width 0 = adds nothing to the size.
        FieldDef::int_(std::string(fd::kAccept), 0),
        FieldDef::uint_(std::string(fd::kDataPacketId), 0),
        FieldDef::int_(std::string(fd::kProtocolType), 0),
        FieldDef::int_(std::string(fd::kOriginAddr), 0),
        FieldDef::uint_(std::string(fd::kAssociation), 0),
        FieldDef::uint_(std::string(fd::kMsduId), 0),
        FieldDef::uint_(std::string(fd::kMsduBits), 0),
        FieldDef::real(std::string(fd::kArrivalTime)),
        FieldDef::uint_(std::string(fd::kAirBits), 0),
        FieldDef::uint_(std::string(fd::kAirPs), 0),
        FieldDef::uint_(std::string(fd::kTxDataRate), 0),
        FieldDef::uint_(std::string(fd::kSignalExtension), 0),
        FieldDef::packet(std::string(fd::kFrameBody)),
    };
    // Set at creation in the reference's file (finding K146).
    return packet::with_set_at_creation(std::move(d), {"PLCP_Preamble_and_Header", "Type", "FCS", "Accept"});
}

FormatDef wlan_control_format() {
    FormatDef d;
    d.name = std::string(fmt_name::kWlanControl);
    d.fields = {
        FieldDef::uint_(std::string(cfd::kPlcp), 57),
        FieldDef::uint_(std::string(cfd::kType), 6),
        FieldDef::uint_(std::string(cfd::kRetry), 1),
        FieldDef{std::string(cfd::kDuration), packet::FieldKind::Double, 16, {}},
        FieldDef::int_(std::string(cfd::kRxAddr), 48),
        FieldDef::int_(std::string(cfd::kTxAddr), 48),
        FieldDef::uint_(std::string(cfd::kFcs), 32),
        FieldDef::uint_(std::string(cfd::kAirBits), 0),
        FieldDef::uint_(std::string(cfd::kAirPs), 0),
        FieldDef::uint_(std::string(cfd::kTxDataRate), 0),
        FieldDef::int_(std::string(cfd::kAccept), 0),
        FieldDef::uint_(std::string(cfd::kSignalExtension), 0),
    };
    // Set at creation in the reference's file (finding K146).
    return packet::with_set_at_creation(std::move(d), {"PLCP_Preamble_and_Header", "Type", "FCS", "Accept"});
}

// MEASURED (fact 11): `wlan_mac_request` carries dest_addr, protocol_type and type_of_service;
// `wlan_mac_ind` carries dest_addr, src_addr and protocol_type.
FormatDef wlan_mac_request_format() {
    FormatDef d;
    d.name = std::string(ici_name::kWlanMacRequest);
    d.fields = {
        // wireless_lan/wlan_mac_request.ic.m declares -1, -1 and 0.
        FieldDef::int_("dest_addr", 64, -1),
        FieldDef::int_("protocol_type", 32, -1),
        FieldDef::int_("type_of_service", 32, 0),
    };
    return d;
}

FormatDef wlan_mac_ind_format() {
    FormatDef d;
    d.name = std::string(ici_name::kWlanMacInd);
    d.fields = {
        // wireless_lan/wlan_mac_ind.ic.m declares -1, -1 and 0.
        FieldDef::int_("dest_addr", 64, -1),
        FieldDef::int_("src_addr", 64, -1),
        FieldDef::int_("protocol_type", 32, 0),
    };
    return d;
}

// The indication the existing ip / arp modules already understand.
FormatDef eth_mac_ind_format() {
    FormatDef d;
    d.name = std::string(ici_name::kEthMacInd);
    d.fields = {
        // ethernet/eth_mac_ind.ic.m declares -1, -1, 0 and 0.
        FieldDef::int_("dest_addr", 64, -1),
        FieldDef::int_("src_addr", 64, -1),
        FieldDef::int_("protocol_type", 32, 0),
        FieldDef::int_("vlan_id", 32, 0),
    };
    return d;
}

void register_formats(packet::FormatRegistry& reg) {
    if (!reg.find(fmt_name::kWlanMac)) (void)reg.add(wlan_mac_format());
    if (!reg.find(fmt_name::kWlanControl)) (void)reg.add(wlan_control_format());
    if (!reg.find(ici_name::kWlanMacRequest)) (void)reg.add(wlan_mac_request_format());
    if (!reg.find(ici_name::kWlanMacInd)) (void)reg.add(wlan_mac_ind_format());
    if (!reg.find(ici_name::kEthMacInd)) (void)reg.add(eth_mac_ind_format());
}

std::uint64_t bits_for_air_time(SimTime t, double rate_bps) {
    if (t.ps() <= 0 || !(rate_bps > 0.0)) return 0;
    // bits = t_seconds * rate = ps * 1e-12 * rate, rounded half up.
    const double bits = static_cast<double>(t.ps()) * 1e-12 * rate_bps;
    if (bits <= 0.0) return 0;
    return static_cast<std::uint64_t>(std::floor(bits + 0.5));
}

SimTime air_time(const PhyParams& phy, std::uint64_t mac_bits, double frame_rate_bps, bool control) {
    return frame_tx_time(phy, mac_bits, frame_rate_bps, control);
}

std::uint64_t charge_air_time(packet::Packet& pk, const PhyParams& phy, std::uint64_t mac_bits,
                              double frame_rate_bps, bool control) {
    if (!pk.valid()) return 0;
    const SimTime t = air_time(phy, mac_bits, frame_rate_bps, control);
    // Findings W41 and W42: at the frame's own rate, as the reference's packet is sized.
    const std::uint64_t total = bits_for_air_time(t, frame_rate_bps);
    // The abstract size replaces the whole record size, the nested `Frame Body` included, so the
    // charged total goes in unmodified.
    pk.set_abstract_size(total);
    const bool control_fmt = pk.format() && pk.format()->name() == fmt_name::kWlanControl;
    const std::string_view air = control_fmt ? cfd::kAirBits : fd::kAirBits;
    (void)pk.set_uint(air, total);
    // Finding W2: the receiving MAC needs the frame's air time to date the start of a reception,
    // and the only thing it can read it off is the frame itself.
    (void)pk.set_uint(control_fmt ? cfd::kAirPs : fd::kAirPs, static_cast<std::uint64_t>(t.ps()));
    // Finding W47: and the rate it was sent at, which the ber stage judges it by.
    (void)pk.set_uint(control_fmt ? cfd::kTxDataRate : fd::kTxDataRate, static_cast<std::uint64_t>(frame_rate_bps));
    // Finding W18's 11g half: and whether 6 us of that air time is the signal extension, which a
    // receiver needs to roll its idle time back by when it could not decode the frame.
    (void)pk.set_uint(control_fmt ? cfd::kSignalExtension : fd::kSignalExtension,
                      carries_signal_extension(phy, frame_rate_bps) ? 1u : 0u);
    return total;
}

}  // namespace netlab::wireless
