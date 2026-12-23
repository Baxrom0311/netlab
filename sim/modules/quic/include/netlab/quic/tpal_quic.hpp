#pragma once
// The `quic` transport under the apps module's TPAL: a TPAL transport interface child, in the
// place the reference's `tpal_intf_tcp_v3` / `tpal_intf_udp_v3` occupy, that carries a TPAL
// session's application packets over a QUIC connection of the node's `quic` module. An
// application selects it the way it selects `udp` or `ddp`: by naming "quic" as the session's
// protocol (an application definition's Transport Protocol, or OpenRequest::protocol).
//
// One QUIC connection per active TPAL session, opened when the session is and closed with it;
// the passive side listens once and answers on the connection a session's first packet came
// on. TPAL's session ports travel with every message (QuicApi::send's application ports), so
// TPAL keeps matching sessions on (TPAL address, ports) exactly as over UDP. There is no CONF
// of the handshake: like UDP's, the open completes at once for TPAL, and what the application
// sends before the handshake is done waits in the quic module (sim/docs/quic.md, "Under TPAL").
//
// The (TPAL address <-> IPv4 address) binding is read-only data the scenario supplies, as for
// the validation harness's UDP transport (sim/modules/validate/src/udp_app_bridge.hpp says why).
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>

#include "netlab/apps/tpal.hpp"
#include "netlab/quic/api.hpp"

namespace netlab::quic {

class TpalQuicTransport final : public apps::tpal::TpalTransport {
public:
    // TPAL address -> dotted IPv4 address of every node a session may name.
    using AddressBook = std::map<std::string, std::string>;

    explicit TpalQuicTransport(std::shared_ptr<const AddressBook> book, int quic_port = static_cast<int>(kDefaultPort));

    std::string protocol() const override { return "quic"; }
    bool open(apps::tpal::TpalRoot& root, apps::tpal::Session& s) override;
    process::KpStatus send(apps::tpal::TpalRoot& root, const apps::tpal::Session& s, packet::Packet wrapper) override;
    void close(apps::tpal::TpalRoot& root, apps::tpal::Session& s) override;
    bool owns_input(process::ObjId src_module) const override;
    Arrival read_arrival(const packet::Ici& ici) const override;

    // Diagnostics (tests).
    std::uint64_t connections_opened() const { return opened_; }
    std::uint64_t unknown_peers() const { return unknown_peers_; }

private:
    bool attach();

    std::shared_ptr<const AddressBook> book_;
    std::map<std::string, std::string> name_by_ip_;
    int quic_port_;
    QuicApi api_;
    bool listening_ = false;
    std::map<std::int64_t, std::int32_t> conn_by_session_;  // active sessions
    // Passive side: the connection a peer's session arrived on, by (peer TPAL address, peer
    // port, local port). Written while TPAL reads an arrival, which is why it is mutable.
    mutable std::map<std::tuple<std::string, std::int32_t, std::int32_t>, std::int32_t> conn_by_peer_;
    std::uint64_t opened_ = 0;
    mutable std::uint64_t unknown_peers_ = 0;
};

}  // namespace netlab::quic
