#pragma once
// Test scaffolding for the quic module: a scripted application on QuicApi, an ip_encap
// stand-in, and a builder for end nodes (app -> quic -> udp -> ip) joined through the shared
// bottleneck router (sim/testing/include/netlab/testing/bottleneck_router.hpp), either in its
// frames mode - the TCP dumbbell's link - or in its sim_link mode - picoquic's own simulated
// link, which the native oracle runs on.
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "netlab/apps/config.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/process/process.hpp"
#include "netlab/quic/api.hpp"
#include "netlab/quic/quic.hpp"
#include "netlab/testing/bottleneck_router.hpp"

namespace netlab::quic::testing {

using process::AttrValue;
using process::Network;
using process::ObjId;
using process::Process;

// ---- the scripted application ------------------------------------------------------------------

struct Action {
    enum class Kind { listen, open, send, close, abort } kind = Kind::listen;
    SimTime at{};
    std::string rem_addr;
    int rem_port = 4433;
    std::uint64_t bytes = 0;  // send: bytes of each message
    int count = 1;            // send: messages
    bool zero_rtt = false, migration = false, multipath = false, datagrams = false;
};

inline Action act(Action::Kind k, SimTime at) {
    Action a;
    a.kind = k;
    a.at = at;
    return a;
}

// What the application saw.
struct AppEvent {
    enum class Kind { opened, refused, established, accepted, closed, message } kind = Kind::opened;
    std::string module;
    SimTime time{};
    std::int32_t conn = 0;
    std::uint64_t bits = 0;      // message size
    std::int64_t command = -1;   // the message's "command" field
    std::int64_t error = 0;      // closed: the peer's error; refused: 0
    std::string text;            // refused: the reason
};

struct AppScript {
    std::vector<Action> actions;
    std::vector<AppEvent>* log = nullptr;
    // Every message sent is a "quic_test_msg" packet whose "command" field is its index.
};

std::mutex& log_mutex();

class TestApp final : public Process {
public:
    explicit TestApp(std::shared_ptr<AppScript> s) : s_(std::move(s)) {}
    static const process::FsmDef& table();
    const process::FsmDef& fsm() const override { return table(); }
    void bind(process::Binder& b) override;

private:
    void init_enter();
    void wait_exit();
    void act(const Action& a);
    void record(AppEvent e);

    std::shared_ptr<AppScript> s_;
    QuicApi api_;
    std::int32_t conn_ = 0;  // the connection the last open made, or the last one accepted
    std::int64_t next_cmd_ = 0;
};

// ---- the ip_encap stand-in ---------------------------------------------------------------------

// Registers as ip_encap; stream 0 joins it to udp, stream 1 to the network (the router).
// Downwards it turns udp's inet_encap_req into the inet_encap_ind the far side's udp reads and
// sends the datagram on, the ICI installed; upwards it hands the datagram to udp as it came.
class TestIp final : public Process {
public:
    static const process::FsmDef& table();
    const process::FsmDef& fsm() const override { return table(); }
    void bind(process::Binder& b) override;

private:
    void init_enter();
    void wait_exit();
    std::string self_;
};

// ---- the network ------------------------------------------------------------------------------

struct Node {
    ObjId node = process::kInvalidObjId, app = process::kInvalidObjId, quic = process::kInvalidObjId,
          udp = process::kInvalidObjId, ip = process::kInvalidObjId, tpal = process::kInvalidObjId;
    std::string addr;
};

struct LinkSpec {
    // frames mode (the TCP dumbbell's): rate, FIFO limit in frames
    std::int64_t rate_bps = 10'000'000;
    int limit = 50;
    // sim_link mode: rate as sim_link reads it, queue delay limit in us (0: none)
    bool simlink = false;
    std::uint64_t queue_delay_max_us = 0;
    double simlink_up_rate_bps = 0;  // the return direction; 0: sim_link's 1 us floor only
    // delays: client -> router and router -> server (and the same on the way back)
    SimTime access_delay = SimTime::from_ms(1);
    SimTime btl_delay = SimTime::from_ms(20);
};

class QuicNet {
public:
    // With `apps_env`, the apps module's models (TPAL among them) are registered too.
    explicit QuicNet(process::NetworkConfig cfg, std::shared_ptr<apps::AppsEnv> apps_env = nullptr);
    Network& net() { return *net_; }
    const Network& net() const { return *net_; }
    std::vector<AppEvent>& log() { return log_; }

    // An end node; `quic_attrs` are set on its quic module.
    Node& add_node(const std::string& name, const std::string& addr, std::vector<Action> actions,
                   const std::vector<std::pair<std::string, AttrValue>>& quic_attrs = {},
                   kernel::PartitionId part = 0);
    // An end node whose quic module serves the apps module's TPAL: app -> tpal -> quic -> udp ->
    // ip, the application's process model `app_model` with `app_attrs`. The TPAL transport is
    // not attached here (the caller attaches a TpalQuicTransport).
    Node& add_tpal_node(const std::string& name, const std::string& addr, const std::string& app_model,
                        const std::vector<std::pair<std::string, AttrValue>>& app_attrs,
                        const std::vector<std::pair<std::string, AttrValue>>& quic_attrs = {},
                        kernel::PartitionId part = 0);
    // client -> router -> server through the bottleneck, and back. The router is in `part`.
    void dumbbell(const Node& client, const Node& server, const LinkSpec& l, kernel::PartitionId part = 0);
    const ::netlab::testing::bottleneck::RouterCounters& counters() const { return *counters_; }

    const QuicProcess* quic(const Node& n) const;

private:
    std::unique_ptr<Network> net_;
    std::vector<AppEvent> log_;
    std::vector<std::unique_ptr<Node>> nodes_;
    std::shared_ptr<::netlab::testing::bottleneck::RouterCounters> counters_ =
        std::make_shared<::netlab::testing::bottleneck::RouterCounters>();
    int routers_ = 0;
};

inline SimTime sec(double s) { return SimTime::from_seconds(s); }

// Every statistic sample of every module, in module and registration order, plus the scalars.
std::string results_digest(const Network& net);
// Bytes received by `n`'s quic module in [t0, t1).
double rx_bytes(const Network& net, const Node& n, double t0, double t1);

}  // namespace netlab::quic::testing
