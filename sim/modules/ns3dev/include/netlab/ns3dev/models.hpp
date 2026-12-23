#pragma once
// netlab::ns3dev - ns-3.46 devices as process models: an 802.11ax access point and station that a
// network document places, configures and joins to the rest of the network like any other module.
// The radio, MAC and PHY are ns-3's (sim/modules/ns3host hosts it); the packets, the time, the
// attributes and the statistics are this product's. See sim/docs/ns3dev.md.
//
// This header names no ns-3 type.
#include <string_view>

#include "netlab/process/module.hpp"

namespace netlab::ns3dev {

// The access point owns the BSS: one ns-3 world holding the access point and every station
// associated with it. Stream 0 is its wired side (to IP, or to anything that sends it packets);
// each pair of streams k >= 1 is the association of one station.
inline constexpr std::string_view kApModel = "ns3_wifi_ax_ap";
// A station: stream 0 is its upper side (IP), the pair of streams 1 its association with an
// access point. Its MAC and PHY live in the access point's world.
inline constexpr std::string_view kStaModel = "ns3_wifi_ax_sta";
// What the access point hands a station with each MSDU: the PPDU that carried it.
inline constexpr std::string_view kRxIndFormat = "ns3_wifi_rx_ind";
// The group of every statistic the two models write.
inline constexpr std::string_view kStatGroup = "802.11ax (ns-3)";

// Registers both models and the ICI format into `net`. Also builds and destroys one BSS in a
// world of its own, once per process, before any world runs, so that every table ns-3 fills on
// first use is filled while that is still allowed (sim/docs/ns3dev.md, "Shared state").
void register_models(process::Network& net);

}  // namespace netlab::ns3dev
