#pragma once
// Application-side wrapper of the quic module's command interface, in the shape of
// `tcp::TcpApi`: it finds the node's quic module through the process registry and issues
// OPEN / LISTEN / CLOSE / ABORT as forced remote interrupts with a `quic_command` ICI installed,
// so that each completes synchronously and its answer (connection id, status, refusal text) can
// be read back; data is a packet sent on the application's stream towards the quic module with
// the connection id in an ICI. Indications come back as remote interrupts (QUICC_IND_*) and
// arriving messages as stream interrupts, each with a `quic_ind` ICI installed.
#include <cstdint>
#include <string>

#include "netlab/packet/packet.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/types.hpp"
#include "netlab/quic/constants.hpp"

namespace netlab::quic {

class QuicApi {
public:
    struct OpenOptions {
        std::string rem_addr;  // dotted IPv4
        int rem_port = static_cast<int>(kDefaultPort);
        // Asked for, refused by name (sim/docs/quic.md, "Refused").
        bool zero_rtt = false, migration = false, multipath = false, datagrams = false;
        // false: no ESTABLISHED / CLOSED remote interrupts for this connection (a caller such as
        // TPAL that has no use for them); arriving messages are delivered either way.
        bool indications = true;
    };
    struct Result {
        std::int32_t conn_id = 0;
        int status = 0;
        std::string error;
        bool ok() const { return status == QUICC_STATUS_OK; }
    };

    // Must be called from inside a process invocation of the application module.
    process::KpStatus attach();
    bool attached() const { return quic_ != process::kInvalidObjId; }
    process::ObjId module() const { return quic_; }

    Result open(const OpenOptions& o);
    Result listen(bool indications = true);
    Result close(std::int32_t conn_id);
    Result abort(std::int32_t conn_id);
    // Queues `pk` on the connection's stream; `app_src_port` / `app_dest_port` travel with it to
    // the receiving application's indication (for a transport above QUIC that names sessions by
    // ports, as TPAL does).
    process::KpStatus send(std::int32_t conn_id, packet::Packet pk, std::int32_t app_src_port = -1,
                           std::int32_t app_dest_port = -1);

private:
    Result command(int code, std::int32_t conn_id, const OpenOptions* o, bool indications = true);
    process::ObjId quic_ = process::kInvalidObjId;
    int out_strm_ = -1;
};

}  // namespace netlab::quic
