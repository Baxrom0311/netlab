#pragma once
// `fr_access`: the frame-relay access device (FRAD) at the attached router.
//
// Stream layout: 0 in and 0 out face the higher layer; port `p` is stream `p + 1` in both
// directions, which is the convention the IP module already uses for its interfaces.
//
// Outbound, per frame:
//   1. find the PVC: the `fr_req` ICI's PVC index or DLCI if the higher layer installed one, and
//      PVC 0 if it installed none. An index or a DLCI the module does not have is *not* PVC 0 -
//      the frame is destroyed and counted in `frames_without_pvc`, because quietly using PVC 0
//      would put the traffic on another PVC's DLCI with another PVC's CIR,
//   2. encapsulate the payload, charging 72 bits (NLPID) or 112 (SNAP),
//   3. either POLICE it - the bit usage counter of `Policer`, which tags with DE inside Be and
//      discards beyond Bc + Be - or SHAPE it, which is the reference's other mode: a byte
//      credit that grows by `Byte Increment` every measurement interval up to `Limit`, frames
//      waiting in a per-PVC queue of `VC Queue Size` frames instead of being dropped,
//   4. queue it for the port and serve the port at its line rate.
//
// Inbound: read FECN, BECN and DE into their status statistics, measure the end-to-end delay
// from the frame's creation time, strip the frame and hand the payload up. The reference's FRAD
// does **not** react to a received BECN - it only records it - so neither does this one.
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/framerelay/config.hpp"
#include "netlab/framerelay/formats.hpp"
#include "netlab/framerelay/policer.hpp"
#include "netlab/framerelay/pvc.hpp"
#include "netlab/framerelay/stats.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

namespace netlab::framerelay {

inline constexpr std::string_view kModelAccess = "fr_access";

// Counters per PVC. The reference publishes none of these as statistics (section 7 of the
// module document says what it publishes instead); they are how the tests assert the policing
// arithmetic exactly.
struct AccessPvcCounters {
    std::uint64_t frames_offered = 0;
    std::uint64_t frames_sent = 0;      // handed to the network
    std::uint64_t frames_tagged = 0;    // sent with DE set by our own policer
    std::uint64_t frames_discarded = 0; // refused by the policer
    std::uint64_t frames_oversize = 0;  // larger than the maximum frame size
    std::uint64_t frames_queue_full = 0;  // refused by the shaping queue
    // The PVC's DLCI does not fit the 10-bit field, so no frame can be built for it. A PVC row
    // with no `DLC Identifier` has the reference's auto-assign value of -1 and lands here, and
    // this module has no signalling to assign a DLCI with (open item 1), so every frame offered
    // to such a PVC is dropped. Counted rather than silently discarded.
    std::uint64_t frames_bad_dlci = 0;
    std::uint64_t frames_received = 0;
    std::uint64_t bits_sent = 0;
    std::uint64_t bits_received = 0;
    std::uint64_t received_with_fecn = 0;
    std::uint64_t received_with_becn = 0;
    std::uint64_t received_with_de = 0;
};

class FrAccess final : public process::Process {
public:
    static const process::FsmDef& table();
    const process::FsmDef& fsm() const override { return table(); }
    void bind(process::Binder& b) override;

    std::size_t pvc_count() const { return pvcs_.size(); }
    const AccessPvcCounters& counters(std::size_t pvc) const;
    const PolicerCounters& policer_counters(std::size_t pvc) const;
    const Policer* policer(std::size_t pvc) const;
    std::uint64_t frames_without_pvc() const { return no_pvc_; }
    // The configuration the model read out of its own attribute tree in `init`. The attribute
    // accessors only resolve inside a simulation context, so this is how a test sees what a
    // model file or a builder call actually produced.
    const AccessConfig& config() const { return cfg_; }
    // The simulation efficiency mode this process read in `init` (finding F13), and how many Tc
    // self interrupts it has scheduled since: none, ever, for a policing PVC in the default mode.
    SimEfficiency sim_efficiency() const { return sim_eff_; }
    std::uint64_t interval_timers_scheduled() const { return tc_scheduled_; }

private:
    struct PvcState {
        AccessPvc cfg{};
        Policer policer{};
        AccessPvcCounters c{};
        std::deque<packet::Packet> shaping_queue;
        // `frames_to_be_transmitted_lptr`: the frames this PVC has ready for the line. The
        // reference keeps one per connection, not one per port (F8).
        std::deque<packet::Packet> tx_queue;
        std::int64_t credit_bytes = 0;     // shaping mode only
        std::int64_t byte_increment = 0;
        std::int64_t traffic_limit = 0;
        double drate_for_util = 0;         // CIR when policed, the line rate when zero-CIR
        // Delay accumulators for `Delay Variance` (Welford, so no catastrophic cancellation).
        std::uint64_t delay_n = 0;
        double delay_mean = 0;
        double delay_m2 = 0;
        bool stats_registered = false;
        process::Stathandle delay{}, delay_var{};
        process::Stathandle load_bits_h{}, load_bits_sec{}, load_pkts{}, load_pkts_sec{};
        process::Stathandle tput_bits_h{}, tput_bits_sec{}, tput_pkts{}, tput_pkts_sec{};
        process::Stathandle out_util{}, in_util{};
        process::Stathandle becn{}, fecn{}, de{}, rer{}, buc{};
    };

    // executives
    void init_enter();
    void idle_exit();

    // conditions. The reference's idle state decides what arrived in its exit executive, which
    // runs before any transition condition is evaluated, and stores the answer in `frame_type`
    // (frms_frad_mgr_v2.pr.c:2046-2086); the conditions then test that. `arrived_` is that
    // variable, and these two report what `idle_exit` already decided (F1).
    bool is_higher_layer_arrival();
    bool is_network_arrival();
    bool is_interval_timer();
    bool is_service_complete();

    // work
    void handle_higher_layer(packet::Packet payload);
    void handle_network(int port, packet::Packet frame);
    // Which local stream index delivers which network port, read off the topology at
    // initialisation rather than assumed (F1). An index the module has no port for answers -1,
    // which is what an arrival from the higher layer gets.
    void stream_ports_init();
    int port_of_stream(int strm) const;
    int out_stream_of_port(int port) const;
    void handle_interval(std::size_t pvc);
    void handle_service_complete(std::int32_t port);
    void offer_to_network(PvcState& p, std::size_t index, packet::Packet frame);
    // What one call of the reference's `frms_frame_transmit_handler` did (F8).
    enum class TxResult : std::uint8_t { Empty, Busy, Sent, Discarded };
    TxResult transmit_attempt(std::size_t index);
    void transmit_handler(std::size_t index);
    void free_port_notify(std::int32_t port, std::size_t me);
    void shape(PvcState& p, std::size_t index);
    // The statistics the reference writes inside `frms_send_frame_to_network`, which runs when
    // the frame is handed to the line and not when it was queued (F4).
    void send_to_network(PvcState& p, std::size_t index, std::uint64_t bits);
    void write_global_load(std::uint64_t bits);
    void write_pvc_rer(PvcState& p);
    void write_global_rer();
    void write_global_throughput(std::uint64_t bits, double delay_sec);
    void register_pvc_stats(PvcState& p, std::size_t index);
    std::optional<std::size_t> pvc_by_index_or_dlci(const packet::Ici* req) const;
    std::optional<std::size_t> pvc_by_port_dlci(std::int32_t port, std::int32_t dlci) const;
    double rate_of(std::int32_t port) const;

    // What the last stream interrupt turned out to be, decided from the arriving packet's
    // format. The reference's `frame_type` has two more values, for the interworking-function
    // paths, and an administrative-frame value this model has no frame for (F1).
    enum class Arrived : std::uint8_t { None, DataFrame, ApplData };

    // Whether PVC `p` has a Tc timer at all in the mode this run is in.
    bool runs_interval_timer(const PvcState& p) const;
    void schedule_interval(std::size_t pvc, SimTime at);

    AccessConfig cfg_{};
    SimEfficiency sim_eff_ = SimEfficiency::TimerManagement;
    std::uint64_t tc_scheduled_ = 0;
    std::vector<PvcState> pvcs_{};
    std::vector<bool> serving_{};
    // The frame a port is transmitting: the reference removes it from the PVC's transmit list
    // when transmission starts, so it is not in any queue while it is on the line (F4). The
    // switch holds its own in the same way (F2/F6).
    std::vector<std::optional<packet::Packet>> in_flight_{};
    // Which PVC owns the frame on the line, and the PVCs that found the port busy and registered
    // for it, in the order they did: the reference's `pvc_prohandle_ptr` list (F8).
    std::vector<std::size_t> in_flight_pvc_{};
    std::vector<std::deque<std::size_t>> waiting_{};
    // Local stream index -> network port, or -1 where no port is wired, and port -> the output
    // stream index that reaches the same far-end module. Both discovered in `stream_ports_init`.
    std::vector<std::int32_t> strm_port_{};
    std::vector<std::int32_t> port_out_strm_{};
    // The output stream the layer above is on: the one whose far end is a module in this node.
    std::int32_t appl_out_strm_ = 0;
    Arrived arrived_ = Arrived::None;
    std::uint64_t no_pvc_ = 0;
    // Our own residual-error-rate pair for the global series; see deviation FR-D3.
    std::uint64_t rer_sent_ = 0, rer_destroyed_ = 0;
    std::uint64_t global_delay_n_ = 0;
    double global_delay_mean_ = 0, global_delay_m2_ = 0;

    process::Stathandle g_delay_{}, g_delay_var_{};
    process::Stathandle g_load_bits_{}, g_load_bits_sec_{}, g_load_pkts_{}, g_load_pkts_sec_{};
    process::Stathandle g_tput_bits_{}, g_tput_bits_sec_{}, g_tput_pkts_{}, g_tput_pkts_sec_{};
    process::Stathandle g_rer_{};
};

}  // namespace netlab::framerelay
