#pragma once
// The one place this module calls picoquic (sim/third_party/picoquic). An Endpoint is one
// picoquic context - one QUIC endpoint, client and server at once - driven entirely from the
// simulation: picoquic is told the time at every call (integer microseconds, its own unit), it
// never reads a clock, and every random byte it or picotls draws comes from this endpoint's own
// stream. See sim/docs/quic.md, "Determinism".
//
// What makes that hold, in one place:
//   * `Scope` is entered around every call into picoquic. It sets the simulated time picoquic
//     reads through `p_simulated_time`, and selects for the calling thread this endpoint's
//     crypto stream (the hook picotls's minicrypto now draws from, third_party change P1) and
//     its public random state (third_party change Q1). Leaving it deselects both, and a draw
//     outside any scope aborts. One endpoint is driven by one process, so by one thread at a
//     time; two endpoints on two threads never share a byte of random state.
//   * The process-wide registrations (cipher suites, key exchanges, congestion algorithms,
//     micro-ecc's RNG function) are made once, under std::call_once, before any endpoint exists.
//   * Connections are identified by a dense id kept in picoquic's per-connection callback
//     context, never by pointer value, so no container order depends on an address.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "netlab/rng/generator.hpp"
#include "picoquic_netlab.h"

struct st_picoquic_quic_t;
struct st_picoquic_cnx_t;

namespace netlab::quic::detail {

using ConnId = std::int32_t;
inline constexpr ConnId kNoConn = 0;

// What picoquic reports, upwards. Called only from inside an Endpoint call, so inside its Scope.
class EndpointEvents {
public:
    virtual ~EndpointEvents() = default;
    // A peer's connection appeared (server side): its id is new.
    virtual void on_new_connection(ConnId c) = 0;
    // The handshake is complete enough for data in both directions (picoquic_callback_ready).
    virtual void on_ready(ConnId c) = 0;
    virtual void on_stream_data(ConnId c, std::uint64_t stream, const std::uint8_t* bytes, std::size_t len,
                                bool fin) = 0;
    // The connection is over (closed by either side, timed out or refused).
    virtual void on_closed(ConnId c, std::uint64_t error) = 0;
    // picoquic asks for up to `max` bytes of `stream`: how many there are now (<= max), and
    // whether more remain after them.
    virtual std::size_t send_available(ConnId c, std::uint64_t stream, std::size_t max, bool& more) = 0;
    // ... and the bytes themselves.
    virtual void send_fill(ConnId c, std::uint64_t stream, std::uint8_t* buf, std::size_t n) = 0;
};

struct OutDatagram {
    std::uint32_t peer_ip = 0;  // host order
    std::uint16_t peer_port = 0;
    std::vector<std::uint8_t> bytes;
};

// The figures of one connection's path, for statistics and tests.
struct PathStats {
    std::uint64_t cwin = 0;
    std::uint64_t smoothed_rtt_us = 0, rtt_min_us = 0;
    std::uint64_t bytes_in_transit = 0;
    std::uint64_t pacing_rate = 0;  // bytes per second
    std::uint64_t packets_sent = 0, packets_received = 0;
    std::uint64_t retransmissions = 0, spurious = 0;
    std::uint64_t losses_found = 0, bytes_lost = 0;
    bool ready = false;
};

class Endpoint {
public:
    // `crypto_seed` seeds this endpoint's crypto stream; `cc` is a picoquic algorithm id
    // ("newreno", "cubic", "bbr", "bbr1", ...); `alpn` must match on both ends.
    Endpoint(EndpointEvents& ev, std::uint64_t crypto_seed, const std::string& cc, const std::string& alpn,
             std::uint64_t now_us);
    ~Endpoint();
    Endpoint(const Endpoint&) = delete;
    Endpoint& operator=(const Endpoint&) = delete;

    bool valid() const { return quic_ != nullptr; }

    // A client connection to `ip:port`, opened and started. kNoConn when picoquic refuses.
    ConnId connect(std::uint32_t ip, std::uint16_t port, std::uint64_t now_us);
    // Asks picoquic to call send_available/send_fill for `stream` of `c`.
    void mark_active(ConnId c, std::uint64_t stream, std::uint64_t now_us);
    void close(ConnId c, std::uint64_t app_error, std::uint64_t now_us);

    // One arriving datagram.
    void incoming(const std::uint8_t* bytes, std::size_t len, std::uint32_t from_ip, std::uint16_t from_port,
                  std::uint32_t to_ip, std::uint16_t to_port, std::uint64_t now_us);
    // The next datagram picoquic wants to send now; false when there is none.
    bool prepare(std::uint64_t now_us, OutDatagram& out);
    // When picoquic next wants to be called (microseconds).
    std::uint64_t next_wake(std::uint64_t now_us);

    PathStats stats(ConnId c) const;
    bool is_client(ConnId c) const;
    bool closed(ConnId c) const;
    // The peer's address of a live connection; false once it is closed.
    bool peer(ConnId c, std::uint32_t& ip, std::uint16_t& port) const;
    // Every congestion algorithm picoquic has registered, by id.
    static std::vector<std::string> algorithms();

    // picoquic's callbacks reach these; public only because they are called from C.
    struct ConnCtx {
        Endpoint* ep = nullptr;
        ConnId id = kNoConn;
        st_picoquic_cnx_t* cnx = nullptr;
        bool client = false;
        bool ready = false;
        bool closed = false;
    };
    int on_callback(ConnCtx* cc, st_picoquic_cnx_t* cnx, std::uint64_t stream, std::uint8_t* bytes,
                    std::size_t length, int event);
    void draw(void* buf, std::size_t len);

private:
    class Scope;
    ConnCtx* adopt(st_picoquic_cnx_t* cnx, bool client);

    EndpointEvents& ev_;
    st_picoquic_quic_t* quic_ = nullptr;
    std::uint64_t sim_time_us_ = 0;          // what picoquic reads through p_simulated_time
    // This endpoint's crypto stream: splitmix64 (Steele, Lea, Flood 2014; the constants are
    // the published ones), seeded by the caller. The same generator as the native oracle's
    // (~/netlab-oracles/picoquic/quic_dumbbell.c), so that one seed is one run in both.
    std::uint64_t crypto_state_;
    picoquic_netlab_public_random_t pub_{};  // this endpoint's public random state
    std::vector<std::unique_ptr<ConnCtx>> conns_;  // index id - 1
    std::string alpn_;
};

}  // namespace netlab::quic::detail
