#pragma once
// The `quic` process model: one QUIC endpoint per module, on picoquic (sim/third_party/
// picoquic), over the node's `udp` module, on the kernel's time. Applications reach it through
// `QuicApi` (api.hpp), the way they reach TCP through `tcp::TcpApi`, and the `apps` module's TPAL
// can select it as the transport `quic` (tpal_quic.hpp). See sim/docs/quic.md.
//
//   application <-> quic <-> udp <-> ip_encap
//
// The module binds one UDP port (attribute "QUIC Port") and runs one picoquic context, which is
// a client and a server at once: an application's OPEN makes a client connection, and a peer's
// connection is accepted and handed to the module's listener (the application that sent
// LISTEN). Each connection carries one byte stream per direction: the client sends on stream 0,
// the server on stream 1 (its first bidirectional stream).
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "netlab/packet/ici.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/process/process.hpp"
#include "netlab/quic/constants.hpp"

namespace netlab::quic {

namespace detail {
class Endpoint;
struct PathStats;
class Events;
}  // namespace detail

using process::Binder;
using process::FsmDef;
using process::ObjId;
using process::Stathandle;

// Where an application packet waits while its bytes cross the network. QUIC carries bytes, and
// a simulated application packet is an object (fields, a size, an identity), so the sender puts
// the object here under a key it writes into the message's first bytes, and the receiver takes
// it out when the last byte of the message has arrived. The key is (sender module, counter), so
// a lookup cannot depend on the partitioning; the receiver only ever asks for a key it has read
// off the wire, which the sender wrote before sending those bytes, so the object is there by
// causality whatever the threads did in between. One board per Network.
class MessageBoard {
public:
    struct Entry {
        packet::Packet pk;
        std::int32_t src_port = -1;   // the application's ports, for a transport above QUIC
        std::int32_t dest_port = -1;  // (TPAL) that names its sessions by them
    };
    void put(std::uint64_t key, Entry e);
    std::optional<Entry> take(std::uint64_t key);
    std::size_t size() const;
    void clear();

private:
    mutable std::mutex mu_;
    std::map<std::uint64_t, Entry> m_;
};
MessageBoard& message_board(process::Network& net);

// Formats (one packet, two ICIs) and the process model, on `net`.
packet::Status register_quic(process::Network& net);
std::vector<packet::FormatDef> all_formats();

// The figures of one connection, for statistics and tests.
struct ConnInfo {
    std::int32_t id = 0;
    bool client = false;
    bool ready = false;
    bool closed = false;
    std::uint64_t close_error = 0;
    std::uint32_t peer_ip = 0;
    std::uint16_t peer_port = 0;
    std::uint64_t bytes_sent = 0;      // stream bytes handed to picoquic
    std::uint64_t bytes_received = 0;  // stream bytes delivered by picoquic
    std::uint64_t messages_delivered = 0;
    // picoquic's own counters for the connection's path (picoquic_internal.h)
    std::uint64_t cwin = 0, smoothed_rtt_us = 0, rtt_min_us = 0;
    std::uint64_t packets_sent = 0, packets_received = 0;
    std::uint64_t retransmissions = 0, spurious = 0, losses_found = 0, bytes_lost = 0;
};

class QuicProcess final : public process::Process {
public:
    QuicProcess();
    ~QuicProcess() override;
    static const FsmDef& table();
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override;

    // Introspection (tests; never part of a compared statistic unless a test says so).
    std::vector<ConnInfo> connections() const;
    std::uint64_t datagrams_sent() const { return dgrams_sent_; }
    std::uint64_t datagrams_received() const { return dgrams_received_; }
    // FNV-1a over (send time in us, length, bytes) of every datagram this endpoint sent: two runs
    // agree on it only if every byte of every datagram, and its time, agree.
    std::uint64_t wire_digest() const { return wire_digest_; }
    std::uint64_t refused() const { return refused_; }
    const std::string& congestion_control() const { return cc_; }

    // What QuicProcess's picoquic events land in (endpoint.hpp); public for the adaptor only.
    struct Conn;
    void ev_new_connection(std::int32_t c);
    void ev_ready(std::int32_t c);
    void ev_stream_data(std::int32_t c, std::uint64_t stream, const std::uint8_t* bytes, std::size_t len, bool fin);
    void ev_closed(std::int32_t c, std::uint64_t error);
    std::size_t ev_send_available(std::int32_t c, std::uint64_t stream, std::size_t max, bool& more);
    void ev_send_fill(std::int32_t c, std::uint64_t stream, std::uint8_t* buf, std::size_t n);

private:
    void init_enter();
    void event_exit();
    bool setup();  // find udp, bind the port, create the endpoint; false until udp is there
    void on_command(int code);
    void on_app_data(int strm);
    void on_datagram(int strm);
    // Hands picoquic every datagram it wants to send now, then re-arms the wake-up.
    void drain();
    void arm(bool sent_any);
    void arm_now();  // a drain at the current time (after a command or new data)
    std::uint64_t now_us() const;
    Conn* conn(std::int32_t id);
    int out_stream_to(ObjId module) const;
    void indicate(const Conn& c, int code, std::uint64_t error);
    bool refuse(std::string_view what);

    std::unique_ptr<detail::Events> events_;
    std::unique_ptr<detail::Endpoint> ep_;
    ObjId own_mod_ = process::kInvalidObjId, own_node_ = process::kInvalidObjId;
    ObjId udp_ = process::kInvalidObjId;
    int udp_out_ = -1;
    std::uint32_t own_ip_ = 0;
    std::int64_t port_ = kDefaultPort;
    std::string cc_ = "newreno", alpn_ = "netlab";
    bool refuse_all_ = false;  // a module attribute asked for something refused
    std::string refuse_what_;
    int setup_tries_ = 0;
    ObjId listener_ = process::kInvalidObjId;
    bool listener_indications_ = true;
    std::vector<std::unique_ptr<Conn>> conns_;  // index id - 1, as the endpoint numbers them
    process::Evhandle wake_{};
    SimTime wake_at_ = SimTime::max();
    std::optional<packet::Ici> udp_ici_;
    std::uint64_t msg_counter_ = 0;
    std::uint64_t dgrams_sent_ = 0, dgrams_received_ = 0, refused_ = 0;
    std::uint64_t wire_digest_ = 1469598103934665603ull;
    Stathandle rx_bytes_{}, tx_bytes_{}, cwnd_{}, rtt_{};
    std::uint64_t last_cwnd_ = 0;
    bool dying_ = false;
    std::int64_t random_seed_ = -1;
};

}  // namespace netlab::quic
