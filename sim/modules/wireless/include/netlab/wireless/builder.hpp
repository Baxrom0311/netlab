#pragma once
// Builder for wireless node models, and `wlan_mac_interface`, the thin layer between a higher
// layer and the MAC.
//
// The module graph and the wiring are the reference's own WLAN station node model (MEASURED,
// fact 6): a MAC with a radio transmitter and a radio receiver, the transmitter's
// `radio transmitter.busy` wired to the MAC's input statistic 1 and the receiver's
// `radio receiver.received power (W)` to input statistic 0, plus a mac-interface module above
// the MAC. The medium module this implementation needs has no counterpart in the reference (its
// kernel does that work), and it is the one addition the builder makes.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/process/module.hpp"
#include "netlab/process/process.hpp"
#include "netlab/wireless/antenna.hpp"
#include "netlab/wireless/constants.hpp"
#include "netlab/wireless/mac.hpp"
#include "netlab/wireless/medium.hpp"

namespace netlab::wireless {

using process::ObjId;

// `wlan_mac_interface`: attaches the `wlan_mac_request` ICI (dest_addr, protocol_type,
// type_of_service) to everything coming down from the higher layer and passes everything coming
// up straight through. Attribute `Destination Address`: -2, "Random", the reference's default
// (finding K221), draws each packet's destination from the network's MAC Addresses table
// (draw_random_destination); -1 is broadcast; any other value is sent to as it is.
class WlanMacInterface final : public Process {
public:
    static const FsmDef& table();
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override;

private:
    void init_enter();
    void idle_exit();
    // The destination of one packet from above: dest_, or a draw when dest_ is Random.
    std::int64_t packet_destination();

    ObjId self_ = process::kInvalidObjId;
    std::int64_t dest_ = kUnsetAddr;
    std::int32_t protocol_ = -1;
    std::int32_t tos_ = 0;
    // The address of the MAC below, which a draw refuses as a destination: the MAC Addresses
    // table's entry whose module is in this node, looked up at the first draw.
    std::optional<std::int64_t> mac_address_;
};

// OMSC_AA_UNINIT_ADDR (`include/oms_auto_addr_support.h:30`): what a draw gives when there is no
// table to draw from.
inline constexpr std::int64_t kAaUninitAddr = -3;
// The draw's limit (`utilities/oms/oms_auto_addr_support.ex.c:773`, `:777`).
inline constexpr int kAaMaxDrawTries = 1024;

// One draw of a random destination, the semantics of oms_aa_dest_addr_get_core
// (`utilities/oms/oms_auto_addr_support.ex.c:733-785`): index = (int) (count * uniform ()),
// repeated while the pick is an invalid destination or the source itself and fewer than 1024
// tries were made. `exhausted` is the package's test, `num_tries == 1024`, made after the loop: it
// is true when the 1024th try was the one that succeeded as well (finding K228), and the caller
// ends the run on it. An empty table gives kAaUninitAddr and no try. `uniform` is
// op_dist_uniform (1.0) of the caller's stream.
struct RandomDestination {
    std::int64_t address = kAaUninitAddr;
    int tries = 0;
    bool exhausted = false;
};
RandomDestination draw_random_destination(const std::vector<process::MacAddressTable::Entry>& entries,
                                          std::int64_t source, const std::function<double()>& uniform);

// The address a native wlan_mac takes: its `Address` attribute, or its module id when that is
// -2 (WlanMac::read_attributes). The network initialisation and the MAC read it the same way.
std::int64_t native_wlan_mac_address(std::int64_t configured, ObjId mac);

// The network initialisation "wireless: the MAC Addresses table": every native `wlan_mac` of a
// node that is up when the run starts, entered in the network's MAC Addresses table at the
// address it will take, an invalid destination when its node runs a bridge (`bridge_dispatch_v2`),
// as the reference's MAC marks itself (`wireless_lan/wlan_mac.pr.c:7386-7400`, `:8419-8420`). An
// address already in the table is left to its first holder; the MAC that wanted it ends the run
// at its INIT in the reference package's words (WlanMac::register_and_check_address).
process::KpStatus register_wlan_mac_addresses(process::Network& net);

struct StationOptions {
    std::int64_t address = kUnsetAddr;         // -2 = derive from the module id
    std::int64_t bss_id = kBssidNotUsed;       // -1 = ad-hoc
    bool access_point = false;
    PhyType phy = PhyType::DsssLong;
    double data_rate_bps = 1'000'000.0;
    int channel = 1;                           // 802.11b channel number
    double transmit_power_w = kDefaultTransmitPowerW;
    double rx_power_threshold_dbm = kDefaultRxPowerThresholdDbm;
    double noise_figure = 1.0;
    double ecc_threshold = 0.0;                // highest tolerated fraction of bit errors
    std::string modulation{stages::kDefaultModulation};
    std::int64_t rts_threshold_octets = kDefaultRtsThresholdOctets;
    std::int64_t frag_threshold_octets = kDefaultFragThresholdOctets;
    int short_retry_limit = kDefaultShortRetryLimit;
    int long_retry_limit = kDefaultLongRetryLimit;
    std::uint64_t buffer_bits = 0;             // 0 = unlimited
    SimTime beacon_interval = kDefaultBeaconInterval;
    // How long a partial reassembly may be held before it is thrown away (finding W10).
    SimTime max_receive_lifetime = kDefaultMaxReceiveLifetime;
    // When set, MSDUs above the 2304-octet maximum are accepted instead of dropped (finding W11).
    bool large_packet_processing = false;

    Position position{};
    Trajectory trajectory{};
    std::optional<AntennaMount> antenna{};

    // When set, a `simple_source` + `wlan_mac_interface` + `Sink` stack is built above the MAC.
    bool with_traffic_stack = true;
    std::int64_t traffic_destination = kBroadcastAddr;
    std::string interarrival = "constant (1.0)";
    std::string packet_size = "constant (1024)";
    double start_time = 1.0;
    double stop_time = -1.0;                   // -1 = never
    // When `with_traffic_stack` is false and this is non-empty, the named model is created above
    // the MAC instead (its stream 0 goes to the mac interface, the MAC's upward stream returns).
    std::string higher_model;

    // When set, the station is the reference's own `wlan_station_adv` node model instead
    // (sim/modules/model/library/devices/wireless_lan.json): the four processors it names, run by
    // these models, and its own stream table -- receiver to MAC input 0, MAC output 0 to the
    // transmitter, interface output 1 to MAC input 1 and back, source to interface input 0,
    // interface output 0 to the sink. The MAC is a PROCESSOR (the reference's `wireless_lan_mac`)
    // and is given `Address` and nothing else: a reference MAC reads its configuration from its
    // own compound attribute, which the model's declarer makes. The fields above that configure
    // the native MAC are not read; the radio fields and the source's three are.
    struct ReferenceLayout {
        std::string mac = "wlan_dispatch";
        std::string interface = "wlan_mac_interface";
        std::string source = "simple_source";
        std::string sink = "sink";
    };
    std::optional<ReferenceLayout> reference_layout{};
};

struct StationNode {
    ObjId node = process::kInvalidObjId;
    ObjId mac = process::kInvalidObjId;
    ObjId mac_if = process::kInvalidObjId;
    ObjId tx = process::kInvalidObjId;
    ObjId rx = process::kInvalidObjId;
    ObjId source = process::kInvalidObjId;
    ObjId sink = process::kInvalidObjId;
    std::size_t tx_radio = 0;
    std::size_t rx_radio = 0;
};

class WlanBuilder {
public:
    // Registers the wireless formats and process models in `net`, installs `shared` and creates
    // the medium module in `medium_partition`.
    WlanBuilder(process::Network& net, WirelessShared& shared,
                kernel::PartitionId medium_partition = 0);

    // A station, an access point (opt.access_point) or an ad-hoc station (opt.bss_id == -1).
    //
    // IMPORTANT: every radio node must share the medium's partition. The reason is netmodel's
    // and it is the same one: a radio's propagation delay varies with mobility and its receiver
    // group is global, so there is no lookahead a partition boundary could be given. The builder
    // therefore ignores any other partition and puts the node with the medium; `partition_used()`
    // reports what it did.
    StationNode add_station(const std::string& name, const StationOptions& opt = {});

    // Mounts an antenna on an already built station's transmitter and receiver.
    void set_antenna(const StationNode& s, AntennaMount a);

    process::Network& network() { return *net_; }
    WirelessShared& shared() { return *shared_; }
    ObjId medium() const { return medium_; }
    kernel::PartitionId partition_used() const { return partition_; }

private:
    // The two radios of a station and their registrations with the shared state.
    void add_radios(StationNode& st, const StationOptions& opt);
    StationNode add_reference_station(StationNode st, const StationOptions& opt);
    process::Network* net_;
    WirelessShared* shared_;
    ObjId medium_ = process::kInvalidObjId;
    kernel::PartitionId partition_ = 0;
    int station_counter_ = 0;
};

// Registers every wireless process model and the packet / ICI formats (idempotent).
void register_models(process::Network& net);

// Registers a station's transmitter `tx` and receiver `rx` (modules running wlan_radio_tx /
// wlan_radio_rx, processors or the RaTx / RaRx objects) with `shared`, with the radio fields of
// `opt`: position, trajectory, PHY, data rate, channel, power, threshold, modulation, noise figure,
// ecc threshold and antenna. What WlanBuilder does for the stations it builds, and what
// attach_to_radio_medium (device_radio.hpp) does for a device document's radios. Answers the two
// radios' indices.
std::pair<std::size_t, std::size_t> register_station_radios(WirelessShared& shared, ObjId node, ObjId tx, ObjId rx,
                                                            ObjId mac, const StationOptions& opt);

}  // namespace netlab::wireless
