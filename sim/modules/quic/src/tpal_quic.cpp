#include "netlab/quic/tpal_quic.hpp"

#include "netlab/process/kp.hpp"

namespace netlab::quic {

using namespace process::kp;
namespace tpal = apps::tpal;

TpalQuicTransport::TpalQuicTransport(std::shared_ptr<const AddressBook> book, int quic_port)
    : book_(std::move(book)), quic_port_(quic_port) {
    if (book_)
        for (const auto& [name, ip] : *book_) name_by_ip_[ip] = name;
}

bool TpalQuicTransport::attach() {
    if (api_.attached()) return true;
    return static_cast<bool>(api_.attach()) && api_.attached();
}

bool TpalQuicTransport::open(tpal::TpalRoot&, tpal::Session& s) {
    if (!attach()) {
        (void)op_sim_error(process::SimErrorKind::Warning, "tpal quic: no quic module in this node", "");
        return false;
    }
    if (!s.active) {
        if (!listening_) listening_ = api_.listen(false).ok();
        return listening_;
    }
    const auto it = book_ ? book_->find(s.remote_address) : AddressBook::const_iterator{};
    if (!book_ || it == book_->end()) {
        ++unknown_peers_;
        (void)op_sim_error(process::SimErrorKind::Recover, "tpal quic: no IPv4 address for", s.remote_address);
        return false;
    }
    QuicApi::OpenOptions o;
    o.rem_addr = it->second;
    o.rem_port = quic_port_;
    o.indications = false;
    const QuicApi::Result r = api_.open(o);
    if (!r.ok()) {
        (void)op_sim_error(process::SimErrorKind::Recover, "tpal quic: the open was refused", r.error);
        return false;
    }
    conn_by_session_[s.id] = r.conn_id;
    ++opened_;
    return true;
}

process::KpStatus TpalQuicTransport::send(tpal::TpalRoot&, const tpal::Session& s, packet::Packet wrapper) {
    std::int32_t conn = 0;
    if (s.active) {
        if (auto it = conn_by_session_.find(s.id); it != conn_by_session_.end()) conn = it->second;
    } else if (auto it = conn_by_peer_.find({s.remote_address, s.remote_port, s.local_port}); it != conn_by_peer_.end()) {
        conn = it->second;
    }
    if (conn == 0 || !attach()) {
        (void)op_pk_destroy(wrapper);
        return process::kp_fail(process::KpError::NotFound);
    }
    return api_.send(conn, std::move(wrapper), s.local_port, s.remote_port);
}

void TpalQuicTransport::close(tpal::TpalRoot&, tpal::Session& s) {
    if (!s.active) return;  // the peer's connection is the peer's to close
    auto it = conn_by_session_.find(s.id);
    if (it == conn_by_session_.end()) return;
    if (attach()) (void)api_.close(it->second);
    conn_by_session_.erase(it);
}

bool TpalQuicTransport::owns_input(process::ObjId src_module) const {
    return api_.attached() && src_module == api_.module();
}

TpalQuicTransport::Arrival TpalQuicTransport::read_arrival(const packet::Ici& ici) const {
    Arrival a;
    const std::string ip = op_ici_attr_get_str(ici, "rem_addr").value_or("");
    if (auto it = name_by_ip_.find(ip); it != name_by_ip_.end())
        a.src_address = it->second;
    else
        ++unknown_peers_;
    a.src_port = static_cast<std::int32_t>(op_ici_attr_get_int64(ici, "app src port").value_or(tpal::kPortUnspec));
    a.dest_port = static_cast<std::int32_t>(op_ici_attr_get_int64(ici, "app dest port").value_or(tpal::kPortUnspec));
    const auto conn = static_cast<std::int32_t>(op_ici_attr_get_int64(ici, "conn_id").value_or(0));
    if (conn != 0 && !a.src_address.empty()) conn_by_peer_[{a.src_address, a.src_port, a.dest_port}] = conn;
    return a;
}

}  // namespace netlab::quic
