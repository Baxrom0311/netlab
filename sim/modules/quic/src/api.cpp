#include "netlab/quic/api.hpp"

#include "netlab/process/module.hpp"

namespace netlab::quic {

using namespace process::kp;
using process::AttrValue;
using process::KpError;
using process::kp_fail;

process::KpStatus QuicApi::attach() {
    auto self = op_id_self();
    if (!self) return kp_fail(self.error());
    auto node = op_topo_parent(*self);
    if (!node) return kp_fail(node.error());
    auto found = process::oms::oms_pr_process_discover(*node, "", {{"protocol", AttrValue{std::string(kProtocolQuic)}}});
    if (!found || found->empty()) return kp_fail(KpError::NotFound);
    auto entry = op_kp_network()->registry().entry(found->front());
    if (!entry) return kp_fail(KpError::NotFound);
    quic_ = entry->module;
    out_strm_ = -1;
    if (auto* m = op_kp_module()) {
        const auto& outs = m->out_streams();
        for (std::size_t i = 0; i < outs.size(); ++i)
            if (outs[i].dest_module == quic_) {
                out_strm_ = static_cast<int>(i);
                break;
            }
    }
    return {};
}

QuicApi::Result QuicApi::command(int code, std::int32_t conn_id, const OpenOptions* o, bool indications) {
    Result r;
    if (!attached()) {
        r.error = "not attached to a quic module";
        return r;
    }
    auto ici = op_ici_create(kCommandIci);
    if (!ici) {
        r.error = "no quic_command format (register_quic)";
        return r;
    }
    (void)op_ici_attr_set_int64(*ici, "conn_id", conn_id);
    (void)op_ici_attr_set_int64(*ici, "indications", (o != nullptr ? o->indications : indications) ? 1 : 0);
    if (o != nullptr) {
        (void)op_ici_attr_set_str(*ici, "rem_addr", o->rem_addr);
        (void)op_ici_attr_set_int64(*ici, "rem_port", o->rem_port);
        (void)op_ici_attr_set_int64(*ici, "zero_rtt", o->zero_rtt ? 1 : 0);
        (void)op_ici_attr_set_int64(*ici, "migration", o->migration ? 1 : 0);
        (void)op_ici_attr_set_int64(*ici, "multipath", o->multipath ? 1 : 0);
        (void)op_ici_attr_set_int64(*ici, "datagrams", o->datagrams ? 1 : 0);
    }
    (void)op_ici_install(*ici);
    const auto st = op_intrpt_force_remote(code, quic_);
    // The answer is in the installed copy, not in `ici` (see udp_app_bridge.cpp).
    if (auto* m = op_kp_module(); m != nullptr && m->installed_ici()) {
        const packet::Ici& back = *m->installed_ici();
        r.conn_id = static_cast<std::int32_t>(op_ici_attr_get_int64(back, "conn_id").value_or(0));
        r.status = static_cast<int>(op_ici_attr_get_int64(back, "status").value_or(0));
        r.error = op_ici_attr_get_str(back, "error").value_or("");
    }
    (void)op_ici_install(std::nullopt);
    (void)op_ici_destroy(*ici);
    if (!st && r.error.empty()) r.error = "the quic module did not answer";
    return r;
}

QuicApi::Result QuicApi::open(const OpenOptions& o) { return command(QUICC_CMD_OPEN, 0, &o); }
QuicApi::Result QuicApi::listen(bool indications) { return command(QUICC_CMD_LISTEN, 0, nullptr, indications); }
QuicApi::Result QuicApi::close(std::int32_t conn_id) { return command(QUICC_CMD_CLOSE, conn_id, nullptr); }
QuicApi::Result QuicApi::abort(std::int32_t conn_id) { return command(QUICC_CMD_ABORT, conn_id, nullptr); }

process::KpStatus QuicApi::send(std::int32_t conn_id, packet::Packet pk, std::int32_t app_src_port,
                                std::int32_t app_dest_port) {
    if (!attached() || out_strm_ < 0) {
        (void)op_pk_destroy(pk);
        return kp_fail(KpError::InvalidStream);
    }
    auto ici = op_ici_create(kCommandIci);
    if (!ici) {
        (void)op_pk_destroy(pk);
        return kp_fail(ici.error());
    }
    (void)op_ici_attr_set_int64(*ici, "conn_id", conn_id);
    (void)op_ici_attr_set_int64(*ici, "app src port", app_src_port);
    (void)op_ici_attr_set_int64(*ici, "app dest port", app_dest_port);
    (void)op_ici_install(*ici);
    auto st = op_pk_send(std::move(pk), out_strm_);
    (void)op_ici_install(std::nullopt);
    (void)op_ici_destroy(*ici);
    return st;
}

}  // namespace netlab::quic
