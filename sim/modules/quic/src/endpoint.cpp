#include "endpoint.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "cert.hpp"

extern "C" {
#include "picoquic.h"
#include "picoquic_internal.h"
#include "picotls.h"
#include "picotls/minicrypto.h"
#include "picotls/netlab_random.h"
#include "tls_api.h"
#include "uECC.h"
}

namespace netlab::quic::detail {
namespace {

// micro-ecc keeps its own RNG function pointer (process-wide, and /dev/urandom by default on
// Linux); it is pointed once at the same per-thread hook as everything else.
int uecc_rng(std::uint8_t* dest, unsigned size) {
    ptls_minicrypto_random_bytes(dest, size);
    return 1;
}

void init_once() {
    static std::once_flag once;
    std::call_once(once, [] {
        picoquic_tls_api_init();
        picoquic_register_all_congestion_control_algorithms();
        uECC_set_rng(&uecc_rng);
    });
}

void random_hook(void* ctx, void* buf, std::size_t len) { static_cast<Endpoint*>(ctx)->draw(buf, len); }

int conn_cb(picoquic_cnx_t* cnx, std::uint64_t stream, std::uint8_t* bytes, std::size_t length,
            picoquic_call_back_event_t ev, void* callback_ctx, void* /*stream_ctx*/) {
    auto* cc = static_cast<Endpoint::ConnCtx*>(callback_ctx);
    return cc->ep->on_callback(cc, cnx, stream, bytes, length, static_cast<int>(ev));
}

// The context's default callback: the first event of a connection picoquic created on its own
// (a client's Initial arriving at this endpoint). The context is the Endpoint, not a ConnCtx.
int default_cb(picoquic_cnx_t* cnx, std::uint64_t stream, std::uint8_t* bytes, std::size_t length,
               picoquic_call_back_event_t ev, void* callback_ctx, void* /*stream_ctx*/) {
    auto* ep = static_cast<Endpoint*>(callback_ctx);
    return ep->on_callback(nullptr, cnx, stream, bytes, length, static_cast<int>(ev));
}

sockaddr_in make_addr(std::uint32_t ip, std::uint16_t port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(ip);
    return a;
}

}  // namespace

// Entered around every call into picoquic: see endpoint.hpp.
class Endpoint::Scope {
public:
    Scope(Endpoint& e, std::uint64_t now_us) {
        e.sim_time_us_ = now_us;
        ptls_netlab_random_select(&random_hook, &e);
        picoquic_netlab_public_random_select(&e.pub_);
    }
    ~Scope() {
        ptls_netlab_random_select(nullptr, nullptr);
        picoquic_netlab_public_random_select(nullptr);
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};

void Endpoint::draw(void* buf, std::size_t len) {
    auto* p = static_cast<std::uint8_t*>(buf);
    while (len > 0) {
        std::uint64_t z = (crypto_state_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        std::uint64_t v = z ^ (z >> 31);
        const std::size_t n = len < 8 ? len : 8;
        for (std::size_t i = 0; i < n; ++i) {
            p[i] = static_cast<std::uint8_t>(v & 0xff);
            v >>= 8;
        }
        p += n;
        len -= n;
    }
}

Endpoint::Endpoint(EndpointEvents& ev, std::uint64_t crypto_seed, const std::string& cc, const std::string& alpn,
                   std::uint64_t now_us)
    : ev_(ev), crypto_state_(crypto_seed), alpn_(alpn) {
    init_once();
    picoquic_netlab_public_random_init(&pub_);
    Scope s(*this, now_us);
    quic_ = picoquic_create(64, nullptr, nullptr, nullptr, alpn_.c_str(), &default_cb, this, nullptr, nullptr,
                            nullptr, now_us, &sim_time_us_, nullptr, nullptr, 0);
    if (quic_ == nullptr) return;
    // The certificate and key, from memory rather than from files: a list picoquic will free(),
    // and minicrypto's P-256 signer, which picoquic also free()s (tls_api.c,
    // picoquic_dispose_sign_certificate).
    auto* certs = static_cast<ptls_iovec_t*>(std::malloc(sizeof(ptls_iovec_t)));
    auto* der = static_cast<std::uint8_t*>(std::malloc(sizeof(kCertDer)));
    auto* signer = static_cast<ptls_minicrypto_secp256r1sha256_sign_certificate_t*>(
        std::malloc(sizeof(ptls_minicrypto_secp256r1sha256_sign_certificate_t)));
    if (certs == nullptr || der == nullptr || signer == nullptr) {
        std::free(certs);
        std::free(der);
        std::free(signer);
        picoquic_free(quic_);
        quic_ = nullptr;
        return;
    }
    std::memcpy(der, kCertDer, sizeof(kCertDer));
    certs[0] = ptls_iovec_init(der, sizeof(kCertDer));
    picoquic_set_tls_certificate_chain(quic_, certs, 1);
    std::uint8_t key[sizeof(kKeyRaw)];
    std::memcpy(key, kKeyRaw, sizeof(key));
    (void)ptls_minicrypto_init_secp256r1sha256_sign_certificate(signer, ptls_iovec_init(key, sizeof(key)));
    static_cast<ptls_context_t*>(quic_->tls_master_ctx)->sign_certificate = &signer->super;
    picoquic_enforce_client_only(quic_, 0);
    // The client accepts the server's certificate without verifying it: minicrypto cannot verify
    // an ECDSA signature (picotls README), and a simulation has no trust to establish.
    picoquic_set_null_verifier(quic_);
    if (const auto* algo = picoquic_get_congestion_algorithm(cc.c_str()))
        picoquic_set_default_congestion_algorithm(quic_, algo);
    else {
        picoquic_free(quic_);
        quic_ = nullptr;
    }
}

Endpoint::~Endpoint() {
    if (quic_ != nullptr) {
        Scope s(*this, sim_time_us_);
        picoquic_free(quic_);
    }
}

Endpoint::ConnCtx* Endpoint::adopt(picoquic_cnx_t* cnx, bool client) {
    auto cc = std::make_unique<ConnCtx>();
    cc->ep = this;
    cc->id = static_cast<ConnId>(conns_.size() + 1);
    cc->cnx = cnx;
    cc->client = client;
    ConnCtx* raw = cc.get();
    conns_.push_back(std::move(cc));
    picoquic_set_callback(cnx, &conn_cb, raw);
    return raw;
}

ConnId Endpoint::connect(std::uint32_t ip, std::uint16_t port, std::uint64_t now_us) {
    if (quic_ == nullptr) return kNoConn;
    Scope s(*this, now_us);
    sockaddr_in to = make_addr(ip, port);
    picoquic_cnx_t* cnx =
        picoquic_create_cnx(quic_, picoquic_null_connection_id, picoquic_null_connection_id,
                            reinterpret_cast<sockaddr*>(&to), now_us, 0, "netlab.quic.test", alpn_.c_str(), 1);
    if (cnx == nullptr) return kNoConn;
    ConnCtx* cc = adopt(cnx, true);
    if (picoquic_start_client_cnx(cnx) != 0) {
        cc->closed = true;
        cc->cnx = nullptr;
        picoquic_delete_cnx(cnx);
        return kNoConn;
    }
    return cc->id;
}

void Endpoint::mark_active(ConnId c, std::uint64_t stream, std::uint64_t now_us) {
    if (c <= 0 || static_cast<std::size_t>(c) > conns_.size()) return;
    ConnCtx& cc = *conns_[static_cast<std::size_t>(c - 1)];
    if (cc.closed || cc.cnx == nullptr) return;
    Scope s(*this, now_us);
    (void)picoquic_mark_active_stream(cc.cnx, stream, 1, nullptr);
}

void Endpoint::close(ConnId c, std::uint64_t app_error, std::uint64_t now_us) {
    if (c <= 0 || static_cast<std::size_t>(c) > conns_.size()) return;
    ConnCtx& cc = *conns_[static_cast<std::size_t>(c - 1)];
    if (cc.closed || cc.cnx == nullptr) return;
    Scope s(*this, now_us);
    (void)picoquic_close(cc.cnx, app_error);
}

void Endpoint::incoming(const std::uint8_t* bytes, std::size_t len, std::uint32_t from_ip, std::uint16_t from_port,
                        std::uint32_t to_ip, std::uint16_t to_port, std::uint64_t now_us) {
    if (quic_ == nullptr) return;
    Scope s(*this, now_us);
    sockaddr_in from = make_addr(from_ip, from_port), to = make_addr(to_ip, to_port);
    // picoquic decrypts in place, so it gets a copy.
    std::vector<std::uint8_t> buf(bytes, bytes + len);
    picoquic_cnx_t* first = nullptr;
    (void)picoquic_incoming_packet_ex(quic_, buf.data(), buf.size(), reinterpret_cast<sockaddr*>(&from),
                                      reinterpret_cast<sockaddr*>(&to), 0, 0, &first, now_us);
}

bool Endpoint::prepare(std::uint64_t now_us, OutDatagram& out) {
    if (quic_ == nullptr) return false;
    Scope s(*this, now_us);
    out.bytes.resize(PICOQUIC_MAX_PACKET_SIZE);
    sockaddr_storage to{}, from{};
    int if_index = 0;
    picoquic_connection_id_t log_cid;
    picoquic_cnx_t* last = nullptr;
    std::size_t len = 0;
    const int ret = picoquic_prepare_next_packet_ex(quic_, now_us, out.bytes.data(), out.bytes.size(), &len, &to,
                                                    &from, &if_index, &log_cid, &last, nullptr);
    if (ret != 0 || len == 0) {
        out.bytes.clear();
        return false;
    }
    out.bytes.resize(len);
    if (to.ss_family != AF_INET) {  // IPv4 only (sim/docs/quic.md)
        out.bytes.clear();
        return false;
    }
    const auto* a = reinterpret_cast<const sockaddr_in*>(&to);
    out.peer_ip = ntohl(a->sin_addr.s_addr);
    out.peer_port = ntohs(a->sin_port);
    return true;
}

std::uint64_t Endpoint::next_wake(std::uint64_t now_us) {
    if (quic_ == nullptr) return UINT64_MAX;
    Scope s(*this, now_us);
    return picoquic_get_next_wake_time(quic_, now_us);
}

int Endpoint::on_callback(ConnCtx* cc, picoquic_cnx_t* cnx, std::uint64_t stream, std::uint8_t* bytes,
                          std::size_t length, int event) {
    const auto ev = static_cast<picoquic_call_back_event_t>(event);
    if (cc == nullptr) {
        cc = adopt(cnx, false);
        ev_.on_new_connection(cc->id);
    }
    switch (ev) {
    case picoquic_callback_stream_data:
    case picoquic_callback_stream_fin:
        ev_.on_stream_data(cc->id, stream, bytes, length, ev == picoquic_callback_stream_fin);
        break;
    case picoquic_callback_prepare_to_send: {
        bool more = false;
        const std::size_t n = ev_.send_available(cc->id, stream, length, more);
        if (std::uint8_t* buf = picoquic_provide_stream_data_buffer(bytes, n, 0, more ? 1 : 0); buf != nullptr)
            ev_.send_fill(cc->id, stream, buf, n);
        break;
    }
    case picoquic_callback_ready:
        if (!cc->ready) {
            cc->ready = true;
            ev_.on_ready(cc->id);
        }
        break;
    case picoquic_callback_close:
    case picoquic_callback_application_close:
    case picoquic_callback_stateless_reset:
        if (!cc->closed) {
            cc->closed = true;
            const std::uint64_t err = cnx != nullptr ? picoquic_get_remote_error(cnx) : 0;
            cc->cnx = nullptr;  // picoquic may delete it from here on
            ev_.on_closed(cc->id, err);
        }
        break;
    default:
        break;
    }
    return 0;
}

PathStats Endpoint::stats(ConnId c) const {
    PathStats p;
    if (c <= 0 || static_cast<std::size_t>(c) > conns_.size()) return p;
    const ConnCtx& cc = *conns_[static_cast<std::size_t>(c - 1)];
    p.ready = cc.ready;
    if (cc.cnx == nullptr) return p;
    const picoquic_cnx_t* x = cc.cnx;
    const picoquic_path_t* path = x->path[0];
    p.cwin = path->cwin;
    p.smoothed_rtt_us = path->smoothed_rtt;
    p.rtt_min_us = path->rtt_min;
    p.bytes_in_transit = path->bytes_in_transit;
    p.pacing_rate = path->pacing.rate;
    p.packets_sent = x->nb_packets_sent;
    p.packets_received = x->nb_packets_received;
    p.retransmissions = x->nb_retransmission_total;
    p.spurious = x->nb_spurious;
    p.losses_found = path->nb_losses_found;
    p.bytes_lost = path->total_bytes_lost;
    return p;
}

bool Endpoint::is_client(ConnId c) const {
    return c > 0 && static_cast<std::size_t>(c) <= conns_.size() && conns_[static_cast<std::size_t>(c - 1)]->client;
}

bool Endpoint::closed(ConnId c) const {
    return c <= 0 || static_cast<std::size_t>(c) > conns_.size() || conns_[static_cast<std::size_t>(c - 1)]->closed;
}

bool Endpoint::peer(ConnId c, std::uint32_t& ip, std::uint16_t& port) const {
    if (c <= 0 || static_cast<std::size_t>(c) > conns_.size()) return false;
    const ConnCtx& cc = *conns_[static_cast<std::size_t>(c - 1)];
    if (cc.cnx == nullptr) return false;
    sockaddr* a = nullptr;
    picoquic_get_peer_addr(cc.cnx, &a);
    if (a == nullptr || a->sa_family != AF_INET) return false;
    const auto* in = reinterpret_cast<const sockaddr_in*>(a);
    ip = ntohl(in->sin_addr.s_addr);
    port = ntohs(in->sin_port);
    return true;
}

std::vector<std::string> Endpoint::algorithms() {
    init_once();
    std::vector<std::string> out;
    for (std::size_t i = 0; i < picoquic_nb_congestion_control_algorithms; ++i)
        out.emplace_back(picoquic_congestion_control_algorithms[i]->congestion_algorithm_id);
    return out;
}

}  // namespace netlab::quic::detail
