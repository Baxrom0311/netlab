#pragma once
// The vocabulary of the `quic` module: process model and protocol names, the command and
// indication codes an application exchanges with it, and its statistics. Ours: the reference
// simulator has no QUIC, so there is no reference vocabulary to keep (sim/docs/quic.md).
#include <cstdint>
#include <string_view>

namespace netlab::quic {

inline constexpr const char* kQuicModel = "quic";
inline constexpr std::string_view kProtocolQuic = "quic";

// Commands: remote interrupts an application forces on the quic module with a `quic_command`
// ICI installed (sim/modules/quic/include/netlab/quic/api.hpp). Answered synchronously in the ICI
// (`conn_id`, `status`, `error`), as the tcp module answers OPEN.
inline constexpr int QUICC_CMD_OPEN = 1;    // active open to rem_addr:rem_port
inline constexpr int QUICC_CMD_LISTEN = 2;  // become the module's listener (accept connections)
inline constexpr int QUICC_CMD_CLOSE = 3;   // graceful close (CONNECTION_CLOSE, application code 0)
inline constexpr int QUICC_CMD_ABORT = 4;   // close with application error 1

// Indications: remote interrupts the quic module schedules for an application, at the current
// time, with a `quic_ind` ICI installed.
inline constexpr int QUICC_IND_ESTABLISHED = 101;  // a connection this application owns is ready
inline constexpr int QUICC_IND_OPEN = 102;         // the listener accepted a connection
inline constexpr int QUICC_IND_CLOSED = 103;       // a connection ended (`error` says how)

// `status` of a command.
inline constexpr int QUICC_STATUS_OK = 1;
inline constexpr int QUICC_STATUS_REFUSED = 2;

// What this embedding does not support, refused by name when an open asks for it (and the
// matching module attributes refuse it for the whole module). sim/docs/quic.md, "Refused".
inline constexpr std::string_view kRefuse0Rtt = "0-RTT";
inline constexpr std::string_view kRefuseMigration = "connection migration";
inline constexpr std::string_view kRefuseMultipath = "multipath";
inline constexpr std::string_view kRefuseDatagrams = "datagrams (RFC 9221)";

// Formats.
inline constexpr std::string_view kDgramFormat = "quic_dgram";    // one UDP payload: the QUIC datagram's bytes
inline constexpr std::string_view kCommandIci = "quic_command";   // application -> quic
inline constexpr std::string_view kIndIci = "quic_ind";           // quic -> application

// Module attributes.
inline constexpr std::string_view kAttrCc = "QUIC Congestion Control";  // newreno | cubic | bbr | bbr1 | ...
inline constexpr std::string_view kAttrPort = "QUIC Port";              // the UDP port of the endpoint
inline constexpr std::string_view kAttrAlpn = "QUIC ALPN";
// The seed of the endpoint's random stream (every byte picoquic and picotls draw: keys, nonces,
// connection ids, packet-number skips). -1, the default: drawn from the module's own random
// stream, so it follows the simulation seed. Set, it pins the endpoint's stream - the native
// oracle's --seed=S is client 2S, server 2S+1.
inline constexpr std::string_view kAttrRandomSeed = "QUIC Random Seed";
inline constexpr std::string_view kAttr0Rtt = "QUIC 0-RTT";            // "Disabled" | "Enabled" (refused)
inline constexpr std::string_view kAttrMigration = "QUIC Migration";    // idem
inline constexpr std::string_view kAttrMultipath = "QUIC Multipath";    // idem
inline constexpr std::string_view kAttrDatagrams = "QUIC Datagrams";    // idem

inline constexpr std::int64_t kDefaultPort = 4433;

// Every application message travels on the wire as its own size in bytes, the first
// kMessageHeaderBytes of which carry its length and its key on the message board; a message
// shorter than that is sent as kMessageHeaderBytes (sim/docs/quic.md, "Application data").
inline constexpr std::size_t kMessageHeaderBytes = 16;  // u64 length, u64 key, little-endian

// Statistics (module-local).
inline constexpr std::string_view kStatRxBytes = "QUIC.Traffic Received (bytes)";
inline constexpr std::string_view kStatTxBytes = "QUIC.Traffic Sent (bytes)";
inline constexpr std::string_view kStatCwnd = "QUIC Connection.Congestion Window Size (bytes)";
inline constexpr std::string_view kStatRtt = "QUIC Connection.Smoothed RTT (sec)";

}  // namespace netlab::quic
