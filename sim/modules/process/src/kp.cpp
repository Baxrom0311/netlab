#include "netlab/process/kp.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <numbers>

#include "envelope.hpp"
#include "netlab/rng/distributions.hpp"

namespace netlab::process::kp {

namespace {

ProcessorModule* cur() { return detail::current_module(); }

#define NETLAB_KP_CTX(var)                                   \
    ProcessorModule* var = ::netlab::process::kp::cur();     \
    if (!(var)) return kp_fail(KpError::NoContext)

KpError map_err(packet::Errc c) {
    switch (c) {
        case packet::Errc::unknown_field: return KpError::NotFound;
        case packet::Errc::type_mismatch: return KpError::TypeMismatch;
        case packet::Errc::out_of_range: return KpError::InvalidArgument;
        case packet::Errc::invalid_format:
        case packet::Errc::duplicate_format: return KpError::InvalidFormat;
        default: return KpError::InvalidArgument;
    }
}

template <class R>
KpResult<std::size_t> field_index(const R& obj, std::string_view f) {
    const auto& fmt = obj.rec().format();
    if (!fmt) return kp_fail(KpError::InvalidFormat);
    auto i = fmt->index_of(f);
    if (!i) return kp_fail(KpError::NotFound);
    return *i;
}

// Direct typed setters on Packet/Ici go through the FieldAccess mixin; a missing format must
// surface as InvalidFormat (the mixin reports an unknown field).
template <class R, class F>
KpStatus typed_set(R& obj, F&& fn) {
    if (!obj.rec().format()) return kp_fail(KpError::InvalidFormat);
    auto s = fn();
    if (!s) return kp_fail(map_err(s.error().code));
    return {};
}

template <class R>
KpStatus rec_set(R& obj, std::string_view f, packet::Value v) {
    auto i = field_index(obj, f);
    if (!i) return kp_fail(i.error());
    auto s = obj.rec_mut().set_at(*i, std::move(v));
    if (!s) return kp_fail(map_err(s.error().code));
    return {};
}

template <class R>
KpStatus rec_set_number(R& obj, std::string_view f, std::int64_t v) {
    auto i = field_index(obj, f);
    if (!i) return kp_fail(i.error());
    const packet::FieldDef& fd = obj.rec().format()->fields()[*i];
    packet::Status s;
    switch (fd.kind) {
        case packet::FieldKind::UInt:
            if (v < 0) return kp_fail(KpError::InvalidArgument);
            s = obj.rec_mut().set_uint(f, static_cast<std::uint64_t>(v));
            break;
        case packet::FieldKind::Int: s = obj.rec_mut().set_int(f, v); break;
        case packet::FieldKind::Double: s = obj.rec_mut().set_double(f, static_cast<double>(v)); break;
        default: return kp_fail(KpError::TypeMismatch);
    }
    if (!s) return kp_fail(map_err(s.error().code));
    return {};
}

// `op_ici_attr_get` on an ICI: an attribute nobody has written reads as the default its format
// declares, and where the format declares none, as the zero of its kind -- 0, 0.0, the empty
// string, the null packet, which is nil for whatever a 64-bit handle stands for. The get SUCCEEDS
// either way. That is the reference's kernel, measured on every kind its ICI files declare
// (finding K2: integer, double and structure; the NLAK probe, 2026-12-24).
//
// From 2026-12-18 to 2026-12-25 this refused an attribute with no declared default, on a reading
// of `ip_encap_v4.pr.c:403-407`, which tests such a get for FAILURE. The reference never takes
// that branch for an unset attribute; it is taken for an attribute the format does not have,
// which `field_index` still refuses. The record keeps its per-field written flag
// (`Record::is_set`), which the packet KPs need (finding K3) and which a hand-written module of
// ours may ask where it wants to tell "never written" from "written as 0"; no KP reports it for
// an ICI, because the reference's does not.
KpResult<packet::Value> ici_get(const packet::Ici& ici, std::string_view f) {
    auto i = field_index(ici, f);
    if (!i) return kp_fail(i.error());
    return ici.rec().at(*i);
}

KpResult<std::int64_t> value_to_int(const packet::Value& v) {
    switch (v.index()) {
        case 0: {
            const auto u = std::get<0>(v);
            if (u > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) return kp_fail(KpError::InvalidArgument);
            return static_cast<std::int64_t>(u);
        }
        case 1: return std::get<1>(v);
        case 2: {
            const double d = std::get<2>(v);
            // the cast is undefined outside the int64 range, so check before converting
            if (!std::isfinite(d) || d < -9.2233720368547758e18 || d >= 9.2233720368547758e18)
                return kp_fail(KpError::InvalidArgument);
            return static_cast<std::int64_t>(d);
        }
        default: return kp_fail(KpError::TypeMismatch);
    }
}

KpResult<double> value_to_double(const packet::Value& v) {
    switch (v.index()) {
        case 0: return static_cast<double>(std::get<0>(v));
        case 1: return static_cast<double>(std::get<1>(v));
        case 2: return std::get<2>(v);
        default: return kp_fail(KpError::TypeMismatch);
    }
}


// What a field contributes to its packet's size. One definition, in the packet module
// (`packet::field_bits`), because this arithmetic lived here as well until 2026-12-20 and the two
// copies already disagreed in shape; see `netlab/packet/record.hpp`.
std::uint64_t value_bits(const packet::FieldDef& fd, const packet::Value& v) {
    return packet::field_bits(fd, v);
}

KpResult<ProcessorModule*> module_same_partition(ProcessorModule* m, ObjId id) {
    if (id == m->objid()) return m;
    ProcessorModule* o = m->network().module(id);
    if (!o) return kp_fail(KpError::InvalidObject);
    if (o->partition() != m->partition()) return kp_fail(KpError::CrossPartition);
    return o;
}

KpResult<Process*> current_process(ProcessorModule* m) {
    Process* p = m->current();
    if (!p) return kp_fail(KpError::NoContext);
    return p;
}

std::string join(std::initializer_list<std::string_view> parts) {
    std::string out;
    for (auto p : parts) {
        if (p.empty()) continue;
        if (!out.empty()) out.push_back(' ');
        out += p;
    }
    return out;
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

}  // namespace

// ---- context ---------------------------------------------------------------------------------

bool op_kp_in_context() { return cur() != nullptr; }
ProcessorModule* op_kp_module() { return cur(); }
Network* op_kp_network() { return cur() ? &cur()->network() : nullptr; }
KpResult<ProcessorModule*> op_kp_module_of(ObjId module) {
    NETLAB_KP_CTX(m);
    ProcessorModule* o = m->network().module(module);
    if (!o) return kp_fail(KpError::InvalidObject);
    return o;
}

// ---- interrupts ------------------------------------------------------------------------------

KpResult<IntrptType> op_intrpt_type() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    return in->type;
}
KpResult<int> op_intrpt_code() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    return in->code;
}
KpResult<int> op_intrpt_strm() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    if (in->type != IntrptType::Stream && in->type != IntrptType::Access) return kp_fail(KpError::WrongInterrupt);
    return in->strm;
}
KpResult<int> op_intrpt_stat() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    if (in->type != IntrptType::Stat) return kp_fail(KpError::WrongInterrupt);
    return in->stat;
}
KpResult<double> op_intrpt_stat_value() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    if (in->type != IntrptType::Stat) return kp_fail(KpError::WrongInterrupt);
    return in->stat_value;
}
KpResult<ObjId> op_intrpt_source() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    return in->source;
}
KpResult<const packet::Ici*> op_intrpt_ici() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    return in->ici ? &*in->ici : nullptr;
}
KpResult<packet::Ici*> op_intrpt_ici_mut() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    if (in->ici_owner == kInvalidObjId) return kp_fail(KpError::NotFound);
    ProcessorModule* owner = m->network().module(in->ici_owner);
    if (!owner) return kp_fail(KpError::NotFound);
    packet::Ici* ici = owner->installed_ici_mut();
    if (!ici) return kp_fail(KpError::NotFound);
    return ici;
}
KpResult<void*> op_intrpt_state_ptr_get() {
    NETLAB_KP_CTX(m);
    const Interrupt* in = m->current_interrupt();
    if (!in) return kp_fail(KpError::NoContext);
    return in->state;
}
KpResult<Evhandle> op_intrpt_schedule_self(SimTime at, int code) {
    NETLAB_KP_CTX(m);
    return m->schedule_self(at, code);
}
KpResult<Evhandle> op_intrpt_schedule_self(double at_seconds, int code) {
    return op_intrpt_schedule_self(SimTime::from_seconds(at_seconds), code);
}
KpResult<Evhandle> op_intrpt_schedule_remote(SimTime at, int code, ObjId module) {
    NETLAB_KP_CTX(m);
    return m->schedule_remote(at, code, module);
}
KpResult<Evhandle> op_intrpt_schedule_remote(double at_seconds, int code, ObjId module) {
    return op_intrpt_schedule_remote(SimTime::from_seconds(at_seconds), code, module);
}
KpResult<Evhandle> op_intrpt_schedule_process(ProHandle h, SimTime at, int code) {
    NETLAB_KP_CTX(m);
    return m->schedule_process(h, at, code);
}
KpResult<Evhandle> op_intrpt_schedule_process(ProHandle h, double at_seconds, int code) {
    return op_intrpt_schedule_process(h, SimTime::from_seconds(at_seconds), code);
}
KpResult<Evhandle> op_intrpt_schedule_call(SimTime at, int code, std::function<void(void*)> fn, void* arg) {
    NETLAB_KP_CTX(m);
    return m->schedule_call(at, code, std::move(fn), arg);
}
KpResult<Evhandle> op_intrpt_schedule_call(double at_seconds, int code, std::function<void(void*)> fn, void* arg) {
    return op_intrpt_schedule_call(SimTime::from_seconds(at_seconds), code, std::move(fn), arg);
}
KpStatus schedule_call_at_endsim(int code, std::function<void(void*)> fn, void* arg) {
    NETLAB_KP_CTX(m);
    return m->schedule_call_at_end(code, std::move(fn), arg);
}
KpStatus op_intrpt_force_remote(int code, ObjId module) {
    NETLAB_KP_CTX(m);
    return m->force_remote(code, module);
}
KpStatus op_intrpt_disable(IntrptType type, int index, bool /*discard_pending*/) {
    NETLAB_KP_CTX(m);
    m->set_intrpt_enabled(type, index, false);
    return {};
}
KpStatus op_intrpt_priority_set(IntrptType type, int code, std::int32_t priority) {
    NETLAB_KP_CTX(m);
    return m->set_intrpt_priority(type, code, priority);
}
KpStatus op_intrpt_enable(IntrptType type, int index) {
    NETLAB_KP_CTX(m);
    m->set_intrpt_enabled(type, index, true);
    return {};
}
KpResult<std::size_t> op_intrpt_clear_self() {
    NETLAB_KP_CTX(m);
    auto p = current_process(m);
    return m->clear_self_intrpts(p ? (*p)->self() : ProHandle{});
}
KpStatus op_intrpt_enable_all() {
    NETLAB_KP_CTX(m);
    m->enable_all_intrpts();
    return {};
}
KpStatus op_intrpt_port_register(PortType type, int index, ProHandle p) {
    NETLAB_KP_CTX(m);
    return m->port_register(type, index, p);
}
KpStatus op_intrpt_port_deregister(PortType type, int index) {
    NETLAB_KP_CTX(m);
    return m->port_deregister(type, index);
}
KpStatus op_intrpt_type_register(IntrptType type, ProHandle p) {
    NETLAB_KP_CTX(m);
    return m->type_register(type, p);
}

// ---- events ----------------------------------------------------------------------------------

// "Does this handle name an event the kernel still holds": true while the event is pending and
// while it is the one being executed, false once it has executed or been cancelled, false for a
// handle that was never assigned. MEASURED 2026-12-22 on OPNET Modeler 14.5.A with the probe
// ~/netlab-oracles/opnet/ema/src/NLENDmk.em.c (every mode prints the same five lines):
//     never-assigned 0, pending 1, executing 1 (asked of the stored handle and of
//     op_ev_current ()), executed 0, cancelled 0.
// Until then this answered `h.valid()` -- "was this handle ever issued", true for ever -- and
// the reference's own source already said that was wrong: utilities/oms/oms_resource_support.ex.c
// :390-394 guards the cancel-and-free of an executed event's record with it (finding K56).
//
// It needs the kernel, so it needs a process context. Asked outside one it cannot answer, and
// it does not guess: a test that wants to know asks the module (ProcessorModule::ev_pending).
bool op_ev_valid(const Evhandle& h) {
    if (!h.valid()) return false;
    ProcessorModule* m = cur();
    if (m == nullptr) {
        std::fputs("netlab: op_ev_valid asked about an issued handle outside a process context; only the kernel "
                   "knows whether its event still exists\n", stderr);
        std::abort();
    }
    if (m->current_interrupt() != nullptr && m->current_evhandle() == h) return true;
    return m->ev_pending(h);
}
KpResult<bool> op_ev_pending(const Evhandle& h) {
    NETLAB_KP_CTX(m);
    return m->ev_pending(h);
}
KpStatus op_ev_cancel(const Evhandle& h) {
    NETLAB_KP_CTX(m);
    return m->ev_cancel(h);
}
KpStatus op_ev_cancel_if_pending(const Evhandle& h) {
    NETLAB_KP_CTX(m);
    if (!h.valid()) return kp_fail(KpError::InvalidHandle);
    if (!m->ev_pending(h)) return {};
    return m->ev_cancel(h);
}
KpStatus op_ev_cancel_if_valid(const Evhandle& h) {
    if (!h.valid()) return {};
    return op_ev_cancel_if_pending(h);
}
SimTime op_ev_time(const Evhandle& h) { return h.time; }
int op_ev_code(const Evhandle& h) { return h.code; }
IntrptType op_ev_type(const Evhandle& h) { return h.type; }
std::uint64_t op_ev_id(const Evhandle& h) { return h.id; }
bool op_ev_equal(const Evhandle& a, const Evhandle& b) { return a == b; }
KpResult<Evhandle> op_ev_current() {
    NETLAB_KP_CTX(m);
    if (!m->current_interrupt()) return kp_fail(KpError::NoContext);
    return m->current_evhandle();
}
KpResult<void*> op_ev_state_install(void* state, void* /*print_proc*/) {
    NETLAB_KP_CTX(m);
    void* const previous = m->installed_state();
    m->install_state(state);
    return previous;
}
namespace {
struct EvRecord {
    void* state = nullptr;
    ObjId source = kInvalidObjId;
    const packet::Ici* ici = nullptr;
};
// `wimax/access_service_net_support.ex.c:464` reads the state of the event it is handling through
// op_ev_current, `rip/rip_ng.pr.c:1183` reads the ICI of a timer it scheduled earlier; both forms
// resolve here.
KpResult<EvRecord> ev_record(ProcessorModule& m, const Evhandle& h) {
    // A forced interrupt is delivered inside the call that raised it and has no event record of
    // the scheduler's, so op_ev_current hands back a handle with no id. It is still the current
    // event, and the reference reads its state through it: the IP observer forces a remote
    // interrupt on each client with the client's record installed as the event state
    // (ip/ip_observer.pr.c:314-316), and rrp_mgr reads it as `op_ev_state (op_ev_current ())`
    // (ref/src/rrp_mgr.pr.c:267-270). Answered for exactly the current forced interrupt's handle.
    if (const Interrupt* in = m.current_interrupt(); in && in->ev_id == 0 && !h.valid()) {
        const Evhandle cur = m.current_evhandle();
        if (cur == h && cur.time == h.time && cur.type == h.type && cur.code == h.code)
            return EvRecord{in->state, in->source, in->ici ? &*in->ici : nullptr};
    }
    if (!h.valid()) return kp_fail(KpError::InvalidHandle);
    if (const Interrupt* in = m.current_interrupt(); in && m.current_evhandle() == h)
        return EvRecord{in->state, in->source, in->ici ? &*in->ici : nullptr};
    if (const ProcessorModule::Envelope* env = m.ev_envelope(h))
        return EvRecord{env->state, env->source, env->ici ? &*env->ici : nullptr};
    return kp_fail(KpError::NotFound);
}
}  // namespace

KpResult<void*> op_ev_state(const Evhandle& h) {
    NETLAB_KP_CTX(m);
    auto r = ev_record(*m, h);
    if (!r) return kp_fail(r.error());
    return r->state;
}
KpResult<ObjId> op_ev_src_id(const Evhandle& h) {
    NETLAB_KP_CTX(m);
    auto r = ev_record(*m, h);
    if (!r) return kp_fail(r.error());
    return r->source;
}
KpResult<const packet::Ici*> op_ev_ici(const Evhandle& h) {
    NETLAB_KP_CTX(m);
    auto r = ev_record(*m, h);
    if (!r) return kp_fail(r.error());
    return r->ici;
}
std::uint64_t op_ev_count() {
    ProcessorModule* m = cur();
    return m ? m->network().sim().events_executed() : 0;
}
KpResult<std::string> op_ev_id_str_get(const Evhandle& h) {
    if (!h.valid()) return kp_fail(KpError::InvalidHandle);
    return "ev " + std::to_string(h.module) + ":" + std::to_string(h.id);
}

// ---- packets ---------------------------------------------------------------------------------

KpResult<packet::Packet> op_pk_create(std::uint64_t size_bits) {
    NETLAB_KP_CTX(m);
    auto pk = packet::Packet::abstract(m->network().packet_ids(m->partition()), m->now(), size_bits);
    pk.attrs_mut().creator = m->objid();
    pk.attrs_mut().stamp_owner = m->objid();  // stamped at creation, time and module (W65)
    return pk;
}
KpResult<packet::Packet> op_pk_create_fmt(std::string_view format) {
    NETLAB_KP_CTX(m);
    auto fmt = m->network().formats().find(format);
    if (!fmt) return kp_fail(KpError::InvalidFormat);
    auto pk = packet::Packet::create(m->network().packet_ids(m->partition()), m->now(), fmt);
    pk.attrs_mut().creator = m->objid();
    pk.attrs_mut().stamp_owner = m->objid();  // stamped at creation, time and module (W65)
    return pk;
}
KpStatus op_pk_destroy(packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    pk = packet::Packet{};  // the body (fields, payload, ICI, attributes) is freed with it
    return {};
}
KpResult<packet::Packet> op_pk_copy(const packet::Packet& pk) {
    NETLAB_KP_CTX(m);
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    packet::Packet c = pk.clone(m->network().packet_ids(m->partition()));  // attributes travel with the body
    // The reference's kernel calls each structure field's copy procedure here (finding K6).
    c.deep_copy_structs();
    return c;
}
KpResult<packet::PacketId> op_pk_id(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return pk.id();
}
KpResult<packet::PacketId> op_pk_tree_id(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    // Finding K9: the ROOT of the copy tree, not the immediate parent. Settled by
    // `umts/umts_support.ex.c:4213-4223` with `:4134`: the stored tree id of an earlier packet is
    // compared against an arriving one to recognise duplicates that "occur when repeaters are in
    // the network, copying and transmitting downlink packets" (`:4242-4243`). A repeater's copy
    // is itself a copy of a copy, so under an immediate-parent reading two duplicates that
    // reached one receiver through different repeaters could never match and the mechanism those
    // lines exist for would never fire.
    return pk.tree_id();
}
KpResult<std::string> op_pk_id_str_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return "pk " + std::to_string(pk.id());
}
KpResult<SimTime> op_pk_creation_time_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return pk.creation_time();
}
KpResult<ObjId> op_pk_creation_mod_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    const std::uint64_t c = pk.attrs().creator;
    if (c == packet::kNoOwner) return kp_fail(KpError::NotFound);
    return static_cast<ObjId>(c);
}
KpResult<std::uint64_t> op_pk_total_size_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return pk.size_bits();
}
// Installs the total by solving for the unstructured BULK, leaving every declared field size
// alone, exactly as the reference does. A total smaller than the structure already occupies
// therefore cannot be expressed and the call FAILS, which is why five of its six cited call sites
// test the return value: `ethernet/ethernet_mac_v2.pr.c:1391` warns, `ip/ip_rte_support.ex.c:5077`
// and `:5139` call `error_proc` with "Unable to set size of fragment." and "... of final
// fragment.", and `applications/tpal_app_support.ex.c:307` and `:459` print and `op_sim_end`
// respectively; only `rsvp/rsvp_msg_support.ex.c:332` ignores it. Finding K10.
//
// Until 2026-12-20 this solved for this layer's structural override and cleared the bulk, which
// reaches the same TOTAL but differs in two observable ways: a later write to a variable-width
// field moved the total here and does not there, and a total below the field sum was obeyed here
// and refused there. What stopped the change was that our application formats declared real field
// widths where the reference's declare pseudo fields of size zero; `FieldSizing` makes those
// sayable (see sim/docs/packet.md), and the formats that relied on the override are declared that
// way in this commit.
KpStatus op_pk_total_size_set(packet::Packet& pk, std::uint64_t bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    // Everything the requested total has to cover whatever happens: this layer's structural size
    // (its declared fields, or an abstract override if a model installed one) plus the
    // encapsulated payload. Only the bulk is free to move.
    const std::uint64_t fixed = pk.structural_size_bits() + (pk.payload() ? pk.payload()->size_bits() : 0);
    if (bits < fixed) return kp_fail(KpError::InvalidArgument);
    pk.set_bulk_size(bits - fixed);
    return {};
}
KpResult<std::uint64_t> op_pk_bulk_size_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return pk.bulk_size();
}
// Unstructured bulk, ADDED to the sizes the format's fields declare. `ip/ip_encap_v4.pr.c:494-549`
// relies on exactly that: the datagram's `data` field is declared zero-sized so that this call can
// carry the encapsulated payload's size while the 160-bit header field still counts.
KpStatus op_pk_bulk_size_set(packet::Packet& pk, std::uint64_t bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    pk.set_bulk_size(bits);
    return {};
}
KpResult<std::string> op_pk_format(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return pk.format() ? pk.format()->name() : std::string{};
}
KpStatus op_pk_format_print_proc_set(std::string_view format, std::string_view field,
                                     Network::FieldPrintProc proc) {
    NETLAB_KP_CTX(m);
    auto fmt = m->network().formats().find(format);
    if (!fmt) return kp_fail(KpError::InvalidFormat);
    if (!fmt->index_of(field)) return kp_fail(KpError::NotFound);
    m->network().set_field_print_proc(std::string(format), std::string(field), std::move(proc));
    return {};
}

namespace {
// What a registered print procedure contributes to a printed packet or ICI: `name=<rendered>` for
// every field of the format that has one, in field order.
std::string rendered_fields(Network& net, const packet::Record& rec) {
    std::string out;
    const auto& fmt = rec.format();
    if (!fmt) return out;
    for (std::size_t i = 0; i < fmt->fields().size(); ++i) {
        auto proc = net.field_print_proc(fmt->name(), fmt->fields()[i].name);
        if (!proc) continue;
        out += " " + fmt->fields()[i].name + "=" + proc(rec.at(i));
    }
    return out;
}
}  // namespace

KpStatus op_pk_print(const packet::Packet& pk) {
    NETLAB_KP_CTX(m);
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    m->network().log_at(*m, m->hname() + ": packet " + std::to_string(pk.id()) + " format='" +
                     (pk.format() ? pk.format()->name() : std::string{}) + "' size=" + std::to_string(pk.size_bits()) +
                     " created=" + to_string(pk.creation_time()) + rendered_fields(m->network(), pk.rec()));
    return {};
}

KpStatus op_pk_nfd_set(packet::Packet& pk, std::string_view field, packet::Value v) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return rec_set(pk, field, std::move(v));
}
KpStatus op_pk_nfd_set_int32(packet::Packet& pk, std::string_view field, std::int32_t v) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return rec_set_number(pk, field, v);
}
KpStatus op_pk_nfd_set_int64(packet::Packet& pk, std::string_view field, std::int64_t v) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return rec_set_number(pk, field, v);
}
KpStatus op_pk_nfd_set_dbl(packet::Packet& pk, std::string_view field, double v) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return typed_set(pk, [&] { return pk.set_double(field, v); });
}
KpStatus op_pk_nfd_set_objid(packet::Packet& pk, std::string_view field, ObjId v) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return rec_set_number(pk, field, static_cast<std::int64_t>(v));
}
KpStatus op_pk_nfd_set_pkt(packet::Packet& pk, std::string_view field, packet::Packet inner) {
    if (!pk.valid() || !inner.valid()) return kp_fail(KpError::InvalidArgument);
    return typed_set(pk, [&] { return pk.set_packet(field, inner); });
}
KpStatus op_pk_nfd_set_ptr(packet::Packet& pk, std::string_view field, void* p) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return typed_set(pk, [&] { return pk.set_uint(field, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(p))); });
}
namespace {
// A declared integer or floating point field that is not set: the fields whose get the
// reference's kernel fails (findings K145 and K149). `index` is inside the format.
bool unset_numeric(const packet::Packet& pk, std::size_t index) {
    const packet::FieldKind kind = pk.format()->fields()[index].kind;
    const bool numeric =
        kind == packet::FieldKind::Int || kind == packet::FieldKind::UInt || kind == packet::FieldKind::Double;
    return numeric && !pk.rec().is_set(index);
}
}  // namespace
KpResult<packet::Value> op_pk_nfd_get(const packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    // An integer or floating point field nobody has set has no value to give: the reference's
    // kernel FAILS the get, leaves the caller's destination as it was and prints nothing
    // (finding K145, measured 2026-12-28: `tcp_seg_v2`'s `MSS Option` and `bpdu_format`'s
    // `root_path_cost`, probe NLUA lines P4 and Q5). A field the format marks set at creation is
    // not such a field (finding K146), and neither is one that has been written, a zero included
    // (finding K3). This is the opposite of an ICI attribute, which reads 0 with SUCCESS when
    // nobody wrote it (finding K2, ici_get above): the two were measured separately and neither
    // may be argued from the other. Until 2026-12-30 this answered 0 with SUCCESS.
    //
    //
    // The measured kinds only. A string or byte field is a kind of ours with no counterpart in
    // the reference's format files; a structure or packet field already fails this get by its
    // own path (struct_get, op_pk_nfd_get_pkt).
    //
    // Every typed named get comes through here, and each was measured by itself on 2026-12-30
    // (finding K149, probe NLUA second visit): op_pk_nfd_get_int32 (F1), _dbl (G1), _int64 (H2),
    // _pkid (L2) and _objid (M2) all fail and leave the destination alone.
    if (unset_numeric(pk, *i)) return kp_fail(KpError::NotFound);
    return pk.rec().at(*i);
}
KpResult<std::int32_t> op_pk_nfd_get_int32(const packet::Packet& pk, std::string_view field) {
    auto v = op_pk_nfd_get(pk, field);
    if (!v) return kp_fail(v.error());
    auto i = value_to_int(*v);
    if (!i) return kp_fail(i.error());
    if (*i < std::numeric_limits<std::int32_t>::min() || *i > std::numeric_limits<std::int32_t>::max())
        return kp_fail(KpError::InvalidArgument);
    return static_cast<std::int32_t>(*i);
}
KpResult<std::int64_t> op_pk_nfd_get_int64(const packet::Packet& pk, std::string_view field) {
    auto v = op_pk_nfd_get(pk, field);
    if (!v) return kp_fail(v.error());
    return value_to_int(*v);
}
KpResult<double> op_pk_nfd_get_dbl(const packet::Packet& pk, std::string_view field) {
    auto v = op_pk_nfd_get(pk, field);
    if (!v) return kp_fail(v.error());
    return value_to_double(*v);
}
KpResult<ObjId> op_pk_nfd_get_objid(const packet::Packet& pk, std::string_view field) {
    auto i = op_pk_nfd_get_int64(pk, field);
    if (!i) return kp_fail(i.error());
    // `kInvalidObjId` stopped being the largest ObjId when it took the reference's own value, so
    // the bound is the type's range and the sentinel is excluded separately.
    if (*i < 0 || *i > static_cast<std::int64_t>(std::numeric_limits<ObjId>::max()) ||
        static_cast<ObjId>(*i) == kInvalidObjId)
        return kp_fail(KpError::InvalidArgument);
    return static_cast<ObjId>(*i);
}
KpResult<packet::Packet> op_pk_nfd_get_pkt(packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    auto inner = pk.get_packet(field);
    if (!inner) return kp_fail(map_err(inner.error().code));
    if (!inner->valid()) return kp_fail(KpError::NotFound);
    // A destructive get hands the nested packet to the caller and leaves the field empty, which is
    // a strip: the value goes back to nil AND the field reads unset (finding K3).
    (void)pk.rec_mut().set_at(*i, packet::default_value(packet::FieldKind::Packet));
    pk.rec_mut().clear_set(*i);
    return *inner;
}
KpResult<void*> op_pk_nfd_get_ptr(const packet::Packet& pk, std::string_view field) {
    auto v = op_pk_nfd_get(pk, field);
    if (!v) return kp_fail(v.error());
    if (v->index() != 0) return kp_fail(KpError::TypeMismatch);
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(std::get<0>(*v)));
}
KpResult<packet::Packet> op_pk_nfd_access_pkt(const packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto inner = pk.get_packet(field);
    if (!inner) return kp_fail(map_err(inner.error().code));
    if (!inner->valid()) return kp_fail(KpError::NotFound);
    return *inner;
}
// The access form fails for a numeric field nobody set exactly as the get does: measured
// 2026-12-30, FAILURE and the destination untouched (finding K149, probe NLUA line I1). Until
// then it answered the field's value whether or not the field was set.
KpResult<packet::Value> op_pk_nfd_access(const packet::Packet& pk, std::string_view field) {
    return op_pk_nfd_get(pk, field);
}
KpResult<bool> op_pk_nfd_is_set(const packet::Packet& pk, std::string_view field) {
    // The per-field flag, not a guess from the value. Finding K3: this used to recompute "is set"
    // as "differs from zero", so a legal 0, 0.0, "" or empty byte string read back as unset.
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    return pk.rec().is_set(*i);
}
KpResult<bool> op_pk_nfd_exists(const packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (!pk.format()) return false;
    return pk.format()->index_of(field).has_value();
}
KpStatus op_pk_nfd_strip(packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    auto s = pk.rec_mut().set_at(*i, packet::initial_value(pk.format()->fields()[*i]));
    if (!s) return kp_fail(map_err(s.error().code));
    // A strip puts the field back to how the format declares it: the declared default (finding K1
    // -- this used to reset to a bare zero regardless) and unset (finding K3).
    pk.rec_mut().clear_set(*i);
    return {};
}
KpResult<std::uint64_t> op_pk_nfd_size(const packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    return pk.rec().declared_field_bits(*i);
}
KpStatus op_pk_nfd_size_set(packet::Packet& pk, std::string_view field, unsigned bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    return op_pk_fd_size_set(pk, *i, bits);
}
KpResult<std::size_t> op_pk_nfd_name_to_index(const packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return field_index(pk, field);
}
KpResult<packet::FieldKind> op_pk_nfd_type(const packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    return pk.format()->fields()[*i].kind;
}

// ---- indexed fields: the format's own, and numbered fields outside it (finding K7) -----------
// The reference's indexed-field API addresses a SPARSE MAP. `include/ip_dgram_sup.h:35-38`
// reserves three indices under the comment "Numbered fields of zero length used for special
// purposes" -- `IPC_DGRAM_FD_INDEX_VRF_INDEX 1000`, `IPC_DGRAM_FD_INDEX_ROUTE_RECORD 500` and
// `IPC_DGRAM_FD_INDEX_6PE 501` -- and `include/oms_rr.h:51` pins 500 again for the route recorder.
// A setter creates the field at any index with an explicit bit size, a strip deletes it, and
// `is_set` reports presence. Ours used to be a dense array bounded by the registered format, every
// entry gated on `index >= fields().size()`, so every one of those calls returned NotFound.
namespace {
// True when `index` is one of the format's own declared fields. Everything else is a numbered
// field, held by the record's sparse side; a packet with no format has only numbered fields, which
// is what `op_pk_create(size)` plus `op_pk_fd_set` gives in the reference.
bool fd_in_format(const packet::Packet& pk, std::size_t index) {
    return pk.format() != nullptr && index < pk.format()->fields().size();
}
}  // namespace

KpStatus op_pk_fd_set(packet::Packet& pk, std::size_t index, packet::Value v) {
    if (!pk.valid() || !pk.format()) return kp_fail(KpError::InvalidFormat);
    if (index >= pk.format()->fields().size()) return kp_fail(KpError::NotFound);
    auto s = pk.rec_mut().set_at(index, std::move(v));
    if (!s) return kp_fail(map_err(s.error().code));
    return {};
}
// The reference's form, with the field's size in bits. For an index the format declares, `bits` is
// ignored here and the field keeps its size -- the reference lets the argument re-declare a
// declared field's width (`rsvp/rsvp_msg_support.ex.c:331-332` sets indices 0 and 1 of the `rsvp`
// format to explicit widths), and op_pk_fd_size_set is how a caller does that; the refport shim's
// struct form of `op_pk_fd_set` calls it. For an index past it, this CREATES the
// numbered field, charged exactly `bits`: `0` is the reference's "pseudo-field, no size"
// (`ip/ip_encap_v4.pr.c:509`, `mpls/mpls_mgr.pr.c:4203-4204`, both commented so).
KpStatus op_pk_fd_set(packet::Packet& pk, std::size_t index, packet::Value v, unsigned bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) return op_pk_fd_set(pk, index, std::move(v));
    auto s = pk.rec_mut().set_sparse(index, std::move(v), bits);
    if (!s) return kp_fail(map_err(s.error().code));
    return {};
}
KpResult<packet::FieldKind> op_pk_fd_type(const packet::Packet& pk, std::size_t index) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) return pk.format()->fields()[index].kind;
    if (const auto* s = pk.rec().find_sparse(index)) return s->def.kind;
    return kp_fail(KpError::NotFound);
}
// By index it is the same field and the same answer: an integer or floating point field nobody
// set FAILS, and the caller's destination stays as it was (finding K149, measured 2026-12-30:
// op_pk_fd_get, op_pk_fd_get_int32 and op_pk_fd_get_dbl, probe NLUA lines C3, D3 and E2; with
// the field written the same calls succeed, C1 and D1). Until then this answered 0 with SUCCESS.
// Every typed by-index get below comes through here. A numbered field exists only once it is
// set, so it has no unset state to fail on.
KpResult<packet::Value> op_pk_fd_get(const packet::Packet& pk, std::size_t index) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) {
        if (unset_numeric(pk, index)) return kp_fail(KpError::NotFound);
        return pk.rec().at(index);
    }
    if (const auto* s = pk.rec().find_sparse(index)) return s->value;
    return kp_fail(KpError::NotFound);
}
// ---- structure fields (finding K6; kp.hpp says what each form does) ----------------------------
namespace {
// Where a structure field lives: the declared index, or the numbered field's.
struct StructSlot {
    bool declared = false;
    std::size_t index = 0;
};
KpResult<StructSlot> struct_slot(const packet::Packet& pk, std::size_t index) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) {
        if (pk.format()->fields()[index].kind != packet::FieldKind::Struct) return kp_fail(KpError::TypeMismatch);
        return StructSlot{true, index};
    }
    const auto* s = pk.rec().find_sparse(index);
    if (s == nullptr) return kp_fail(KpError::NotFound);
    if (s->value.index() != 6) return kp_fail(KpError::TypeMismatch);
    return StructSlot{false, index};
}
const packet::StructRef& struct_at(const packet::Packet& pk, StructSlot slot) {
    if (slot.declared) return std::get<6>(pk.rec().at(slot.index));
    return std::get<6>(pk.rec().find_sparse(slot.index)->value);
}
KpStatus struct_put(packet::Packet& pk, StructSlot slot, packet::StructRef v) {
    if (slot.declared) {
        auto st = pk.rec_mut().set_at(slot.index, packet::Value{std::in_place_index<6>, std::move(v)});
        if (!st) return kp_fail(map_err(st.error().code));
        return {};
    }
    const unsigned bits = pk.rec().find_sparse(slot.index)->def.bits;
    auto st = pk.rec_mut().set_sparse(slot.index, packet::Value{std::in_place_index<6>, std::move(v)}, bits);
    if (!st) return kp_fail(map_err(st.error().code));
    return {};
}
KpResult<void*> struct_access(packet::Packet& pk, std::size_t index, bool for_write) {
    auto slot = struct_slot(pk, index);
    if (!slot) return kp_fail(slot.error());
    if (slot->declared && !pk.rec().is_set(index)) return kp_fail(KpError::NotFound);
    // For a write, detach this packet's body from any other handle sharing it first: a body two
    // handles share holds ONE copy of the value, so only after the detach does the block's count
    // say how many packets hold it.
    if (for_write) (void)pk.rec_mut();
    const packet::StructRef& cur = struct_at(pk, *slot);
    if (!cur.block) return kp_fail(KpError::NotFound);
    // Read-only, or this packet the block's one holder: the block itself.
    if (!for_write || cur.block.use_count() == 1) return cur.block.get();
    // Another packet shares it: write to a copy of this packet's own. Detaching the body first
    // (rec_mut) is what may have made the count 2; the copy is made after it, from the value the
    // detached body holds.
    packet::StructRef mine = cur.deep_copy();
    if (mine.block == cur.block) return cur.block.get();  // no copy procedure: shared, as given
    void* raw = mine.block.get();
    if (auto st = struct_put(pk, *slot, std::move(mine)); !st) return kp_fail(st.error());
    return raw;
}
KpResult<void*> struct_get(packet::Packet& pk, std::size_t index) {
    auto slot = struct_slot(pk, index);
    if (!slot) return kp_fail(slot.error());
    if (slot->declared && !pk.rec().is_set(index)) return kp_fail(KpError::NotFound);
    packet::StructRef cur = struct_at(pk, *slot);  // one more holder while this runs
    if (!cur.block) return kp_fail(KpError::NotFound);
    // Strip the field first, so that `cur` may be the block's one holder.
    if (slot->declared) {
        (void)pk.rec_mut().set_at(index, packet::default_value(packet::FieldKind::Struct));
        pk.rec_mut().clear_set(index);
    } else {
        (void)pk.rec_mut().strip_sparse(index);
    }
    if (void* p = cur.release()) return p;
    // Still shared by another packet: the caller gets a copy of its own.
    packet::StructRef mine = cur.deep_copy();
    if (mine.block == cur.block) return kp_fail(KpError::Unimplemented);  // no copy procedure to make one with
    void* p = mine.release();
    return p;
}
}  // namespace

KpStatus op_pk_fd_set_struct(packet::Packet& pk, std::size_t index, packet::StructRef v, unsigned bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index) && pk.format()->fields()[index].kind != packet::FieldKind::Struct)
        return kp_fail(KpError::TypeMismatch);
    return op_pk_fd_set(pk, index, packet::Value{std::in_place_index<6>, std::move(v)}, bits);
}
KpStatus op_pk_nfd_set_struct(packet::Packet& pk, std::string_view field, packet::StructRef v) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    return op_pk_fd_set_struct(pk, *i, std::move(v), 0);
}
KpResult<void*> op_pk_fd_access_struct(packet::Packet& pk, std::size_t index, bool for_write) {
    return struct_access(pk, index, for_write);
}
KpResult<void*> op_pk_nfd_access_struct(packet::Packet& pk, std::string_view field, bool for_write) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    return struct_access(pk, *i, for_write);
}
KpResult<void*> op_pk_fd_get_struct(packet::Packet& pk, std::size_t index) { return struct_get(pk, index); }
KpResult<void*> op_pk_nfd_get_struct(packet::Packet& pk, std::string_view field) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    auto i = field_index(pk, field);
    if (!i) return kp_fail(i.error());
    return struct_get(pk, *i);
}

// The largest index the packet carries, over the format's fields and its numbered fields alike.
KpResult<std::size_t> op_pk_fd_max_index(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    const auto& sp = pk.rec().sparse();
    const std::size_t declared = pk.format() ? pk.format()->fields().size() : 0;
    if (declared == 0 && sp.empty()) return kp_fail(KpError::NotFound);
    // sparse() is sorted ascending, so the last entry is the largest index.
    const std::size_t highest_sparse = sp.empty() ? 0 : sp.back().index;
    if (declared == 0) return highest_sparse;
    return sp.empty() ? declared - 1 : std::max(declared - 1, highest_sparse);
}
KpResult<std::uint64_t> op_pk_fd_size(const packet::Packet& pk, std::size_t index) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) return pk.rec().declared_field_bits(index);
    if (const auto* s = pk.rec().find_sparse(index)) return value_bits(s->def, s->value);
    return kp_fail(KpError::NotFound);
}
KpStatus op_pk_fd_size_set(packet::Packet& pk, std::size_t index, unsigned bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) {
        auto s = pk.rec_mut().resize_at(index, bits);
        if (!s) return kp_fail(map_err(s.error().code));
        return {};
    }
    const auto* sp = pk.rec().find_sparse(index);
    if (!sp) return kp_fail(KpError::NotFound);
    packet::Value v = sp->value;
    auto s = pk.rec_mut().set_sparse(index, std::move(v), bits);
    if (!s) return kp_fail(map_err(s.error().code));
    return {};
}
KpStatus op_pk_fd_strip(packet::Packet& pk, std::size_t index) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (!fd_in_format(pk, index)) {
        // A numbered field is DELETED, not put back to a default -- the format declares none for
        // it. `ip/ip_rte_support.ex.c:12214` strips the VRF index once the table has been chosen
        // "to prevent other nodes from accidentally looking at this locally significant field".
        if (!pk.rec_mut().strip_sparse(index)) return kp_fail(KpError::NotFound);
        return {};
    }
    auto s = pk.rec_mut().set_at(index, packet::initial_value(pk.format()->fields()[index]));
    if (!s) return kp_fail(map_err(s.error().code));
    // See op_pk_nfd_strip: the declared default (K1) and unset (K3).
    pk.rec_mut().clear_set(index);
    return {};
}
KpResult<bool> op_pk_fd_is_set(const packet::Packet& pk, std::size_t index) {
    // See op_pk_nfd_is_set: the flag, not the value (finding K3).
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    // For a numbered field the flag IS its presence -- which is the test
    // `ip/ip_rte_support.ex.c:12202` makes before reading the VRF index, on a packet that may
    // never have carried one.
    if (!fd_in_format(pk, index)) return pk.rec().find_sparse(index) != nullptr;
    return pk.rec().is_set(index);
}

namespace {
// Typed indexed-field setters go through the record's numeric conversion so an int32 written to
// a double field lands as a double, like OPNET's typed setters.
KpStatus fd_set_number(packet::Packet& pk, std::size_t index, std::int64_t v) {
    if (!pk.valid() || !pk.format()) return kp_fail(KpError::InvalidFormat);
    if (index >= pk.format()->fields().size()) return kp_fail(KpError::NotFound);
    const packet::FieldDef& fd = pk.format()->fields()[index];
    switch (fd.kind) {
        case packet::FieldKind::UInt:
            if (v < 0) return kp_fail(KpError::InvalidArgument);
            return op_pk_fd_set(pk, index, packet::Value{static_cast<std::uint64_t>(v)});
        case packet::FieldKind::Int: return op_pk_fd_set(pk, index, packet::Value{v});
        case packet::FieldKind::Double: return op_pk_fd_set(pk, index, packet::Value{static_cast<double>(v)});
        default: return kp_fail(KpError::TypeMismatch);
    }
}
// The same for the reference's four-argument form: a declared index keeps the three-argument
// behaviour, and anything past it becomes a numbered field of the stated size. A numbered integer
// field is signed, which is what every reference call site writes into one (a VRF index, a route
// record flag); there is no declaration to convert towards. Finding K7.
KpStatus fd_set_number(packet::Packet& pk, std::size_t index, std::int64_t v, unsigned bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) return fd_set_number(pk, index, v);
    return op_pk_fd_set(pk, index, packet::Value{v}, bits);
}
}  // namespace

KpStatus op_pk_fd_set_int32(packet::Packet& pk, std::size_t index, std::int32_t v) {
    return fd_set_number(pk, index, v);
}
KpStatus op_pk_fd_set_int32(packet::Packet& pk, std::size_t index, std::int32_t v, unsigned bits) {
    return fd_set_number(pk, index, v, bits);
}
KpStatus op_pk_fd_set_int64(packet::Packet& pk, std::size_t index, std::int64_t v) {
    return fd_set_number(pk, index, v);
}
KpStatus op_pk_fd_set_int64(packet::Packet& pk, std::size_t index, std::int64_t v, unsigned bits) {
    return fd_set_number(pk, index, v, bits);
}
KpStatus op_pk_fd_set_dbl(packet::Packet& pk, std::size_t index, double v) {
    if (!pk.valid() || !pk.format()) return kp_fail(KpError::InvalidFormat);
    if (index >= pk.format()->fields().size()) return kp_fail(KpError::NotFound);
    if (pk.format()->fields()[index].kind != packet::FieldKind::Double) return fd_set_number(pk, index, static_cast<std::int64_t>(v));
    return op_pk_fd_set(pk, index, packet::Value{v});
}
KpStatus op_pk_fd_set_dbl(packet::Packet& pk, std::size_t index, double v, unsigned bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) return op_pk_fd_set_dbl(pk, index, v);
    return op_pk_fd_set(pk, index, packet::Value{v}, bits);
}
KpStatus op_pk_fd_set_objid(packet::Packet& pk, std::size_t index, ObjId v) {
    return fd_set_number(pk, index, static_cast<std::int64_t>(v));
}
KpStatus op_pk_fd_set_objid(packet::Packet& pk, std::size_t index, ObjId v, unsigned bits) {
    return fd_set_number(pk, index, static_cast<std::int64_t>(v), bits);
}
KpStatus op_pk_fd_set_pkid(packet::Packet& pk, std::size_t index, packet::PacketId v) {
    if (v > static_cast<packet::PacketId>(std::numeric_limits<std::int64_t>::max())) return kp_fail(KpError::InvalidArgument);
    return fd_set_number(pk, index, static_cast<std::int64_t>(v));
}
KpStatus op_pk_fd_set_pkid(packet::Packet& pk, std::size_t index, packet::PacketId v, unsigned bits) {
    if (v > static_cast<packet::PacketId>(std::numeric_limits<std::int64_t>::max())) return kp_fail(KpError::InvalidArgument);
    return fd_set_number(pk, index, static_cast<std::int64_t>(v), bits);
}
KpStatus op_pk_fd_set_ptr(packet::Packet& pk, std::size_t index, void* p) {
    if (!pk.valid() || !pk.format()) return kp_fail(KpError::InvalidFormat);
    if (index >= pk.format()->fields().size()) return kp_fail(KpError::NotFound);
    if (pk.format()->fields()[index].kind != packet::FieldKind::UInt) return kp_fail(KpError::TypeMismatch);
    return op_pk_fd_set(pk, index, packet::Value{static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(p))});
}
// `utilities/oms/oms_rr.ex.c:348` is this call: `op_pk_fd_set_ptr (pkptr, OMSC_RR_FD_INDEX, ...,
// 0, ...)` on index 500, a field no format declares. The pointer is still stored as an unsigned
// value with no copy or free procedure -- that part is finding K6 and is untouched here.
KpStatus op_pk_fd_set_ptr(packet::Packet& pk, std::size_t index, void* p, unsigned bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) return op_pk_fd_set_ptr(pk, index, p);
    return op_pk_fd_set(pk, index, packet::Value{static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(p))},
                        bits);
}
KpStatus op_pk_fd_set_info(packet::Packet& pk, std::size_t index, void* p) { return op_pk_fd_set_ptr(pk, index, p); }
KpStatus op_pk_fd_set_info(packet::Packet& pk, std::size_t index, void* p, unsigned bits) {
    return op_pk_fd_set_ptr(pk, index, p, bits);
}
KpStatus op_pk_fd_set_pkt(packet::Packet& pk, std::size_t index, packet::Packet inner) {
    if (!pk.valid() || !pk.format()) return kp_fail(KpError::InvalidFormat);
    if (index >= pk.format()->fields().size()) return kp_fail(KpError::NotFound);
    if (pk.format()->fields()[index].kind != packet::FieldKind::Packet) return kp_fail(KpError::TypeMismatch);
    return op_pk_fd_set(pk, index, packet::Value{packet::nested(std::move(inner))});
}
KpStatus op_pk_fd_set_pkt(packet::Packet& pk, std::size_t index, packet::Packet inner, unsigned bits) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (fd_in_format(pk, index)) return op_pk_fd_set_pkt(pk, index, std::move(inner));
    return op_pk_fd_set(pk, index, packet::Value{packet::nested(std::move(inner))}, bits);
}
KpResult<std::int32_t> op_pk_fd_get_int32(const packet::Packet& pk, std::size_t index) {
    auto i = op_pk_fd_get_int64(pk, index);
    if (!i) return kp_fail(i.error());
    if (*i < std::numeric_limits<std::int32_t>::min() || *i > std::numeric_limits<std::int32_t>::max())
        return kp_fail(KpError::InvalidArgument);
    return static_cast<std::int32_t>(*i);
}
KpResult<std::int64_t> op_pk_fd_get_int64(const packet::Packet& pk, std::size_t index) {
    auto v = op_pk_fd_get(pk, index);
    if (!v) return kp_fail(v.error());
    return value_to_int(*v);
}
KpResult<double> op_pk_fd_get_dbl(const packet::Packet& pk, std::size_t index) {
    auto v = op_pk_fd_get(pk, index);
    if (!v) return kp_fail(v.error());
    return value_to_double(*v);
}
KpResult<ObjId> op_pk_fd_get_objid(const packet::Packet& pk, std::size_t index) {
    auto i = op_pk_fd_get_int64(pk, index);
    if (!i) return kp_fail(i.error());
    // `kInvalidObjId` stopped being the largest ObjId when it took the reference's own value, so
    // the bound is the type's range and the sentinel is excluded separately.
    if (*i < 0 || *i > static_cast<std::int64_t>(std::numeric_limits<ObjId>::max()) ||
        static_cast<ObjId>(*i) == kInvalidObjId)
        return kp_fail(KpError::InvalidArgument);
    return static_cast<ObjId>(*i);
}
KpResult<packet::PacketId> op_pk_fd_get_pkid(const packet::Packet& pk, std::size_t index) {
    auto i = op_pk_fd_get_int64(pk, index);
    if (!i) return kp_fail(i.error());
    if (*i < 0) return kp_fail(KpError::InvalidArgument);
    return static_cast<packet::PacketId>(*i);
}
KpResult<void*> op_pk_fd_get_ptr(const packet::Packet& pk, std::size_t index) {
    auto v = op_pk_fd_get(pk, index);
    if (!v) return kp_fail(v.error());
    if (v->index() != 0) return kp_fail(KpError::TypeMismatch);
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(std::get<0>(*v)));
}
KpResult<packet::Packet> op_pk_fd_get_pkt(packet::Packet& pk, std::size_t index) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (!fd_in_format(pk, index)) {
        const auto* s = pk.rec().find_sparse(index);
        if (s == nullptr || s->value.index() != 5) return kp_fail(KpError::NotFound);
        const auto& nested = std::get<5>(s->value);
        if (!nested || !nested->valid()) return kp_fail(KpError::NotFound);
        packet::Packet inner = *nested;
        // Destructive, and for a numbered field that means the field goes away entirely (K7).
        (void)pk.rec_mut().strip_sparse(index);
        return inner;
    }
    auto v = pk.rec().at(index);
    if (v.index() != 5 || !std::get<5>(v) || !std::get<5>(v)->valid()) return kp_fail(KpError::NotFound);
    packet::Packet inner = *std::get<5>(v);
    // See op_pk_nfd_get_pkt: a destructive get is a strip of that field (finding K3).
    (void)pk.rec_mut().set_at(index, packet::default_value(packet::FieldKind::Packet));
    pk.rec_mut().clear_set(index);
    return inner;
}
KpResult<void*> op_pk_fd_access_ptr(const packet::Packet& pk, std::size_t index) { return op_pk_fd_get_ptr(pk, index); }
KpResult<void*> op_pk_fd_access_read_only_ptr(const packet::Packet& pk, std::size_t index) {
    return op_pk_fd_get_ptr(pk, index);
}
KpResult<void*> op_pk_nfd_access_read_only_ptr(const packet::Packet& pk, std::string_view field) {
    return op_pk_nfd_get_ptr(pk, field);
}
KpResult<std::size_t> op_pk_name_to_index(std::string_view format, std::string_view field) {
    NETLAB_KP_CTX(m);
    auto fmt = m->network().formats().find(format);
    if (!fmt) return kp_fail(KpError::InvalidFormat);
    auto i = fmt->index_of(field);
    if (!i) return kp_fail(KpError::NotFound);
    return *i;
}
KpStatus op_pk_bcast_unique() { return kp_fail(KpError::Unimplemented); }

KpStatus op_pk_encap(packet::Packet& outer, packet::Packet inner) {
    if (!outer.valid() || !inner.valid()) return kp_fail(KpError::InvalidArgument);
    outer.encapsulate(std::move(inner));
    return {};
}
KpResult<packet::Packet> op_pk_decap(packet::Packet& outer) {
    if (!outer.valid()) return kp_fail(KpError::InvalidArgument);
    auto inner = outer.decapsulate();
    if (!inner) return kp_fail(KpError::NotFound);
    return std::move(*inner);
}
KpResult<packet::Packet> op_pk_encap_pk_get(packet::Packet& outer) { return op_pk_decap(outer); }
KpResult<const packet::Packet*> op_pk_encap_pk_access(const packet::Packet& outer) {
    if (!outer.valid()) return kp_fail(KpError::InvalidArgument);
    return outer.payload();
}
namespace {
// "Packets that have the OMSC_RR_ENCAP_FLAG_INDEX set on them (or packets that encapsulate such
// packets) qualify" -- oms_rr.h:132-135. In the reference a packet encapsulates another by
// carrying it in a FIELD (op_pk_nfd_set_pkt and its numbered form; 1 368 call sites), so the
// search has to go through packet-valued fields, named and numbered, as well as through this
// product's own payload chain. Until 2026-12-22 it followed the payload chain only, which no
// ported reference model uses: a tracer packet inside an IP datagram's `data` field read as
// unflagged from outside (finding K52).
//
// UNVERIFIED against the reference: whether its kernel answers this by searching, as here, or by
// OR-ing the inner packet's flags into the outer one when the field is set
// (op_kp_cover.h:924-925 reads one word of the outer packet's own body, which suggests the
// latter). The two differ in one case only -- the flagged packet has since been taken OUT of the
// field: a search then says false, an inherited flag would still say true. No ported caller asks
// after a decapsulation; oms_pkt_analyzer.ex.c:286,341-343 and oms_bgutil.ex.c:1343 ask of a
// packet they have just received.
bool encap_flag_in(const packet::Packet& pk, std::uint32_t bit) {
    if (!pk.valid()) return false;
    if ((pk.attrs().encap_flags & bit) != 0) return true;
    if (const packet::Packet* inner = pk.payload(); inner != nullptr && encap_flag_in(*inner, bit)) return true;
    const auto nested_has = [bit](const packet::Value& v) {
        if (v.index() != 5) return false;
        const auto& n = std::get<5>(v);
        return n && n->valid() && encap_flag_in(*n, bit);
    };
    if (pk.format()) {
        const std::size_t count = pk.format()->fields().size();
        for (std::size_t i = 0; i < count; ++i)
            if (pk.format()->fields()[i].kind == packet::FieldKind::Packet && nested_has(pk.rec().at(i)))
                return true;
    }
    for (const auto& s : pk.rec().sparse())
        if (nested_has(s.value)) return true;
    return false;
}
}  // namespace

KpStatus op_pk_encap_flag_set(packet::Packet& pk, int index) {
    if (!pk.valid() || index < 0 || index > 31) return kp_fail(KpError::InvalidArgument);
    pk.attrs_mut().encap_flags |= (std::uint32_t{1} << index);
    return {};
}
KpResult<bool> op_pk_encap_flag_is_set(const packet::Packet& pk, int index) {
    if (!pk.valid() || index < 0 || index > 31) return kp_fail(KpError::InvalidArgument);
    return encap_flag_in(pk, std::uint32_t{1} << index);
}

KpStatus op_pk_ici_set(packet::Packet& pk, packet::Ici ici) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    pk.set_ici(std::move(ici));
    return {};
}
KpResult<const packet::Ici*> op_pk_ici_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return pk.ici();
}
KpStatus op_pk_priority_set(packet::Packet& pk, double priority) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    pk.attrs_mut().priority = priority;
    return {};
}
KpResult<double> op_pk_priority_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return pk.attrs().priority;
}
KpStatus op_pk_stamp(packet::Packet& pk) {
    NETLAB_KP_CTX(m);
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    packet::Attrs& a = pk.attrs_mut();
    a.stamp_time = m->now();
    a.stamp_owner = m->objid();
    return {};
}
// Finding W65: every packet carries a stamp from its creation (Packet::create), so the time never
// fails for a valid packet; until 2026-12-31 a packet nothing stamped failed here and the C shim
// turned that into OPC_DBL_INVALID, 3e100. The module can still be unknown, for a packet a native
// model built without a KP; then op_pk_stamp_mod_get fails as before.
// op_pk_copy keeps the stamp (Packet::clone keeps the attributes). UNVERIFIED in the reference:
// its probe copied at the instant of the stamp (run.txt, A4), which cannot tell a kept stamp from
// a new one.
KpResult<SimTime> op_pk_stamp_time_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return pk.attrs().stamp_time;
}
KpResult<ObjId> op_pk_stamp_mod_get(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (pk.attrs().stamp_owner == packet::kNoOwner) return kp_fail(KpError::NotFound);
    return static_cast<ObjId>(pk.attrs().stamp_owner);
}

KpStatus op_pk_send(packet::Packet pk, int outstrm) {
    NETLAB_KP_CTX(m);
    return m->pk_send(std::move(pk), outstrm, SimTime{}, false, false);
}
KpStatus op_pk_send_delayed(packet::Packet pk, int outstrm, SimTime delay) {
    NETLAB_KP_CTX(m);
    return m->pk_send(std::move(pk), outstrm, delay, false, false);
}
KpStatus op_pk_send_delayed(packet::Packet pk, int outstrm, double delay_seconds) {
    return op_pk_send_delayed(std::move(pk), outstrm, SimTime::from_seconds(delay_seconds));
}
KpStatus op_pk_send_forced(packet::Packet pk, int outstrm) {
    NETLAB_KP_CTX(m);
    return m->pk_send(std::move(pk), outstrm, SimTime{}, false, true);
}
KpStatus op_pk_send_quiet(packet::Packet pk, int outstrm) {
    NETLAB_KP_CTX(m);
    return m->pk_send(std::move(pk), outstrm, SimTime{}, true, false);
}
KpStatus op_pk_deliver(packet::Packet pk, ObjId module, int instrm) {
    NETLAB_KP_CTX(m);
    return m->pk_deliver(std::move(pk), module, instrm, SimTime{}, false, false);
}
KpStatus op_pk_deliver_delayed(packet::Packet pk, ObjId module, int instrm, SimTime delay) {
    NETLAB_KP_CTX(m);
    return m->pk_deliver(std::move(pk), module, instrm, delay, false, false);
}
KpStatus op_pk_deliver_forced(packet::Packet pk, ObjId module, int instrm) {
    NETLAB_KP_CTX(m);
    return m->pk_deliver(std::move(pk), module, instrm, SimTime{}, false, true);
}
KpStatus op_pk_deliver_quiet(packet::Packet pk, ObjId module, int instrm) {
    NETLAB_KP_CTX(m);
    return m->pk_deliver(std::move(pk), module, instrm, SimTime{}, true, false);
}
KpResult<packet::Packet> op_pk_get(int instrm) {
    NETLAB_KP_CTX(m);
    return m->pk_get(instrm);
}

// ---- streams ---------------------------------------------------------------------------------

KpResult<SimTime> op_q_insert_time(const packet::Packet& pk) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    if (pk.attrs().queue_time == SimTime::max()) return kp_fail(KpError::NotFound);
    return pk.attrs().queue_time;
}
KpResult<SimTime> op_q_wait_time(const packet::Packet& pk) {
    NETLAB_KP_CTX(m);
    auto t = op_q_insert_time(pk);
    if (!t) return kp_fail(t.error());
    return m->now() - *t;
}

KpResult<bool> op_strm_empty(int instrm) {
    NETLAB_KP_CTX(m);
    return m->strm_empty(instrm);
}
KpStatus op_strm_flush(int instrm) {
    NETLAB_KP_CTX(m);
    return m->strm_flush(instrm);
}
KpStatus op_strm_access(int instrm) {
    NETLAB_KP_CTX(m);
    return m->strm_access(instrm);
}

// ---- ICIs ------------------------------------------------------------------------------------

KpResult<packet::Ici> op_ici_create(std::string_view format) {
    NETLAB_KP_CTX(m);
    auto fmt = m->network().formats().find(format);
    if (!fmt) return kp_fail(KpError::InvalidFormat);
    return packet::Ici(fmt);
}
KpStatus op_ici_destroy(packet::Ici& ici) {
    ici = packet::Ici{};
    return {};
}
KpStatus op_ici_install(std::optional<packet::Ici> ici) {
    NETLAB_KP_CTX(m);
    m->install_ici(std::move(ici));
    return {};
}
KpStatus ici_install_from(const packet::Ici& ici, const void* origin) {
    NETLAB_KP_CTX(m);
    m->install_ici(ici, origin);
    return {};
}
void ici_refresh_installed(const void* origin, const packet::Ici& now) {
    ProcessorModule* m = cur();
    if (m == nullptr || origin == nullptr || m->installed_ici_origin() != origin) return;
    m->install_ici(now, origin);
}
void ici_forget_origin(const void* origin) {
    ProcessorModule* m = cur();
    if (m == nullptr || origin == nullptr || m->installed_ici_origin() != origin) return;
    // The copy stays installed, as it was before K75; only the link to the freed object goes.
    m->install_ici(m->installed_ici(), nullptr);
}
KpStatus op_ici_attr_set(packet::Ici& ici, std::string_view attr, packet::Value v) { return rec_set(ici, attr, std::move(v)); }
KpStatus op_ici_attr_set_int32(packet::Ici& ici, std::string_view attr, std::int32_t v) { return rec_set_number(ici, attr, v); }
KpStatus op_ici_attr_set_int64(packet::Ici& ici, std::string_view attr, std::int64_t v) { return rec_set_number(ici, attr, v); }
KpStatus op_ici_attr_set_dbl(packet::Ici& ici, std::string_view attr, double v) {
    return typed_set(ici, [&] { return ici.set_double(attr, v); });
}
KpStatus op_ici_attr_set_ptr(packet::Ici& ici, std::string_view attr, void* p) {
    return typed_set(ici, [&] { return ici.set_uint(attr, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(p))); });
}
KpStatus op_ici_attr_set_str(packet::Ici& ici, std::string_view attr, std::string v) {
    return typed_set(ici, [&] { return ici.set_string(attr, std::move(v)); });
}
KpResult<packet::Value> op_ici_attr_get(const packet::Ici& ici, std::string_view attr) { return ici_get(ici, attr); }
KpResult<std::int32_t> op_ici_attr_get_int32(const packet::Ici& ici, std::string_view attr) {
    auto v = ici_get(ici, attr);
    if (!v) return kp_fail(v.error());
    auto i = value_to_int(*v);
    if (!i) return kp_fail(i.error());
    if (*i < std::numeric_limits<std::int32_t>::min() || *i > std::numeric_limits<std::int32_t>::max())
        return kp_fail(KpError::InvalidArgument);
    return static_cast<std::int32_t>(*i);
}
KpResult<std::int64_t> op_ici_attr_get_int64(const packet::Ici& ici, std::string_view attr) {
    auto v = ici_get(ici, attr);
    if (!v) return kp_fail(v.error());
    return value_to_int(*v);
}
KpResult<double> op_ici_attr_get_dbl(const packet::Ici& ici, std::string_view attr) {
    auto v = ici_get(ici, attr);
    if (!v) return kp_fail(v.error());
    return value_to_double(*v);
}
KpResult<void*> op_ici_attr_get_ptr(const packet::Ici& ici, std::string_view attr) {
    auto v = ici_get(ici, attr);
    if (!v) return kp_fail(v.error());
    if (v->index() != 0) return kp_fail(KpError::TypeMismatch);
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(std::get<0>(*v)));
}
KpResult<std::string> op_ici_attr_get_str(const packet::Ici& ici, std::string_view attr) {
    auto v = ici_get(ici, attr);
    if (!v) return kp_fail(v.error());
    if (v->index() != 3) return kp_fail(KpError::TypeMismatch);
    return std::get<3>(*v);
}
KpResult<bool> op_ici_attr_exists(const packet::Ici& ici, std::string_view attr) {
    if (!ici.format()) return false;
    return ici.format()->index_of(attr).has_value();
}
KpResult<std::string> op_ici_format(const packet::Ici& ici) {
    if (!ici.format()) return kp_fail(KpError::InvalidFormat);
    return ici.format()->name();
}
KpStatus op_ici_print(const packet::Ici& ici) {
    NETLAB_KP_CTX(m);
    m->network().log_at(*m, m->hname() + ": ici format='" + (ici.format() ? ici.format()->name() : std::string{}) +
                                "'" + rendered_fields(m->network(), ici.rec()));
    return {};
}
KpResult<std::uint64_t> op_ici_id(const packet::Ici&) { return kp_fail(KpError::Unimplemented); }
KpStatus op_ici_format_print_proc_set(std::string_view format, std::string_view attr,
                                      Network::FieldPrintProc proc) {
    NETLAB_KP_CTX(m);
    auto fmt = m->network().formats().find(format);
    if (!fmt) return kp_fail(KpError::InvalidFormat);
    if (!fmt->index_of(attr)) return kp_fail(KpError::NotFound);
    m->network().set_field_print_proc(std::string(format), std::string(attr), std::move(proc));
    return {};
}

// ---- statistics ------------------------------------------------------------------------------

KpResult<Stathandle> op_stat_reg(std::string_view name, int index, StatScope scope) {
    NETLAB_KP_CTX(m);
    return m->stat_reg(name, index, scope);
}
KpStatus op_stat_write(const Stathandle& h, double v) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, h.module);
    if (!o) return kp_fail(o.error());
    return (*o)->stat_write(h, v, m->now());
}
KpStatus op_stat_write_t(const Stathandle& h, double v, SimTime t) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, h.module);
    if (!o) return kp_fail(o.error());
    return (*o)->stat_write(h, v, t);
}
KpStatus op_stat_write_t(const Stathandle& h, double v, double t_seconds) {
    return op_stat_write_t(h, v, SimTime::from_seconds(t_seconds));
}
KpResult<double> op_stat_read(const Stathandle& h) {
    NETLAB_KP_CTX(m);
    if (!m->stat_valid(h)) return kp_fail(KpError::InvalidStat);
    const auto& rec = m->stats()[h.index];
    if (!rec.written) return OPC_DBL_INVALID;
    return rec.last;
}
KpStatus op_stat_scalar_write(std::string_view name, double v) {
    NETLAB_KP_CTX(m);
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    m->scalar_write(name, v);
    return {};
}
KpStatus op_stat_annotate(const Stathandle& h, std::string_view text) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, h.module);
    if (!o) return kp_fail(o.error());
    return (*o)->stat_annotate(h, text);
}
bool op_stat_valid(const Stathandle& h) {
    ProcessorModule* m = cur();
    if (!m) return h.valid();
    auto o = module_same_partition(m, h.module);
    if (!o) return false;
    return (*o)->stat_valid(h);
}
KpResult<int> op_strm_max_index_in() {
    NETLAB_KP_CTX(m);
    return m->max_in_stream();
}
KpResult<int> op_strm_max_index_out() {
    NETLAB_KP_CTX(m);
    return m->max_out_stream();
}

KpResult<double> op_stat_local_read(int instat_index) {
    NETLAB_KP_CTX(m);
    auto v = m->instat(instat_index);
    if (!v) {
        if (v.error() == KpError::NotFound) return OPC_DBL_INVALID;
        return kp_fail(v.error());
    }
    return *v;
}
KpResult<Stathandle> op_stat_obj_reg(ObjId obj, std::string_view name, int index, StatScope scope) {
    NETLAB_KP_CTX(m);
    return m->stat_obj_reg(obj, name, index, scope);
}
// Both are pure reads of a declaration, so neither can move a sample or depend on a partitioning.
// Finding U5; the layer that uses them is netlab/process/dim_stat.hpp.
KpResult<int> op_stat_dim_size_get(std::string_view name, StatScope scope) {
    NETLAB_KP_CTX(m);
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    return m->network().declared_stat_dim(m->objid(), name, scope).value_or(0);
}
KpResult<int> op_stat_obj_dim_size_get(std::string_view name, ObjId module_id) {
    NETLAB_KP_CTX(m);
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    if (!m->network().valid(module_id)) return kp_fail(KpError::InvalidObject);
    // LOCAL only: the reference's own comment at `oms_dim_stat_support.ex.c:139-142` records that
    // this KP does not take a scope and answers 0 for a global statistic, and that the scope-taking
    // `op_stat_dim_size_get` beside it exists for exactly that reason.
    return m->network().declared_stat_dim(module_id, name, StatScope::Local).value_or(0);
}
KpStatus op_stat_rename(const Stathandle& h, std::string_view display_name) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, h.module);
    if (!o) return kp_fail(o.error());
    return (*o)->stat_rename(h, display_name);
}

// ---- simulation ------------------------------------------------------------------------------

KpResult<SimTime> op_sim_time() {
    NETLAB_KP_CTX(m);
    return m->now();
}
KpResult<double> op_sim_time_sec() {
    NETLAB_KP_CTX(m);
    return m->now().seconds();
}
KpStatus op_sim_end(std::string_view line1, std::string_view line2, std::string_view line3, std::string_view line4) {
    NETLAB_KP_CTX(m);
    m->network().end_simulation(m->objid(), join({line1, line2, line3, line4}), m->now());
    return {};
}
KpStatus op_sim_message(std::string_view line1, std::string_view line2) {
    NETLAB_KP_CTX(m);
    m->network().log_at(*m, m->hname() + ": " + join({line1, line2}));
    return {};
}
KpStatus op_sim_error(SimErrorKind kind, std::string_view line1, std::string_view line2) {
    NETLAB_KP_CTX(m);
    const std::string text = join({line1, line2});
    switch (kind) {
        case SimErrorKind::Abort:
            m->network().report(RunError{RunError::Kind::SimError, m->objid(), m->hname() + ": " + text, m->now()});
            m->network().end_simulation(m->objid(), "error: " + text, m->now());
            break;
        case SimErrorKind::Recover:
            m->network().report(
                RunError{RunError::Kind::SimError, m->objid(), m->hname() + ": (recoverable) " + text, m->now()});
            break;
        case SimErrorKind::Warning: m->network().log_at(*m, m->hname() + ": warning: " + text); break;
        case SimErrorKind::Diagnostic: m->network().log_at(*m, m->hname() + ": diagnostic: " + text); break;
    }
    return {};
}
// SimE_Debug (`p_fsm_dec.h:76`): the flag both ODB trace gates test before the registry.
bool op_sim_debug() {
    ProcessorModule* m = ::netlab::process::kp::cur();
    return m != nullptr && m->network().debug_mode();
}
// Semantics from `ip/ip_ot_support.ex.c:215`, which names its report table "at End of Simulation"
// when this is true and "at <n> seconds" otherwise.
bool op_sim_at_end() {
    ProcessorModule* m = cur();
    if (!m) return false;
    const Interrupt* in = m->current_interrupt();
    return (in && in->type == IntrptType::EndSim) || m->in_end_call() || m->network().finished();
}
// `utilities/oms/oms_ext_file_support.ex.c:83` asks for OPC_SIM_INFO_OUTPUT_FILE_NAME and builds a
// file name from it; the value is a simulation attribute here, as it is there.
KpResult<double> op_sim_info_get_dbl(SimInfo which) {
    NETLAB_KP_CTX(m);
    switch (which) {
        case SimInfo::ElapsedTime: return 0.0;  // kp.hpp says why it is fixed
        case SimInfo::ExecutedEvents:
            if (m->network().config().partitions > 1) return kp_fail(KpError::Unimplemented);
            // The kernel counts an event once it has run (scheduler.cpp), and the reference's
            // count includes the one executing: oms_sim_stat_collect corrects for exactly that
            // ("This event is being double counted as it is included both in op_sim_info_get and
            // in op_ev_count", utilities/oms/oms_sim_stat_collect.pr.c:176-180).
            return static_cast<double>(m->network().sim().events_executed() + 1);
        case SimInfo::OutputFileName: break;
    }
    return kp_fail(KpError::InvalidArgument);
}
KpResult<std::string> op_sim_info_get(SimInfo which) {
    NETLAB_KP_CTX(m);
    if (which != SimInfo::OutputFileName) return kp_fail(KpError::InvalidArgument);
    auto v = m->network().sim_attr("output file name");
    if (!v || v->index() != 2) return kp_fail(KpError::NotFound);
    return std::get<2>(*v);
}
// `utilities/oms/oms_basetraf.ex.c:2337-2340` treats a value below zero as undefined.
double op_sim_base_time_get() {
    ProcessorModule* m = cur();
    if (!m) return -1.0;
    auto v = m->network().sim_attr("base time");
    if (!v) return -1.0;
    if (v->index() == 1) return std::get<1>(*v);
    if (v->index() == 0) return static_cast<double>(std::get<0>(*v));
    return -1.0;
}
bool op_sim_anim() {
    ProcessorModule* m = cur();
    if (!m) return false;
    auto v = m->network().sim_attr("animation");
    if (!v) return false;
    if (v->index() == 0) return std::get<0>(*v) != 0;
    if (v->index() == 1) return std::get<1>(*v) != 0.0;
    if (v->index() == 2) return std::get<2>(*v) == "enabled" || std::get<2>(*v) == "yes";
    return false;
}

// ---- program utilities -----------------------------------------------------------------------

std::unique_ptr<List> op_prg_list_create() { return std::make_unique<List>(); }
void op_prg_list_init(List& l) { l.items.clear(); }
int op_prg_list_size(const List& l) { return static_cast<int>(l.items.size()); }

namespace {
KpResult<std::size_t> list_pos(const List& l, int pos, bool for_insert) {
    const std::size_t n = l.items.size();
    if (pos == OPC_LISTPOS_HEAD) return std::size_t{0};
    if (pos == OPC_LISTPOS_TAIL) {
        if (for_insert) return n;
        if (n == 0) return kp_fail(KpError::InvalidArgument);
        return n - 1;
    }
    if (pos < 0) return kp_fail(KpError::InvalidArgument);
    const auto p = static_cast<std::size_t>(pos);
    if (for_insert ? p > n : p >= n) return kp_fail(KpError::InvalidArgument);
    return p;
}
}  // namespace

KpStatus op_prg_list_insert(List& l, void* elem, int pos) {
    auto p = list_pos(l, pos, true);
    if (!p) return kp_fail(p.error());
    l.items.insert(l.items.begin() + static_cast<std::ptrdiff_t>(*p), elem);
    return {};
}
KpResult<void*> op_prg_list_access(const List& l, int pos) {
    auto p = list_pos(l, pos, false);
    if (!p) return kp_fail(p.error());
    return l.items[*p];
}
KpResult<void*> op_prg_list_remove(List& l, int pos) {
    auto p = list_pos(l, pos, false);
    if (!p) return kp_fail(p.error());
    void* e = l.items[*p];
    l.items.erase(l.items.begin() + static_cast<std::ptrdiff_t>(*p));
    return e;
}
void op_prg_list_free(List& l) { l.items.clear(); }
KpStatus op_prg_list_insert_sorted(List& l, void* elem, const std::function<int(const void*, const void*)>& cmp) {
    if (!cmp) return kp_fail(KpError::InvalidArgument);
    auto it = l.items.begin();
    for (; it != l.items.end(); ++it)
        if (cmp(elem, *it) < 0) break;
    l.items.insert(it, elem);
    return {};
}
KpStatus op_prg_list_sort(List& l, const std::function<int(const void*, const void*)>& cmp) {
    if (!cmp) return kp_fail(KpError::InvalidArgument);
    std::stable_sort(l.items.begin(), l.items.end(), [&](const void* a, const void* b) { return cmp(a, b) < 0; });
    return {};
}
KpResult<int> op_prg_list_elem_find(const List& l, const void* elem) {
    for (std::size_t i = 0; i < l.items.size(); ++i)
        if (l.items[i] == elem) return static_cast<int>(i);
    return kp_fail(KpError::NotFound);
}
KpStatus op_prg_list_elems_copy(const List& from, List& to) {
    to.items.insert(to.items.end(), from.items.begin(), from.items.end());
    return {};
}
KpStatus op_prg_list_map(const List& l, const std::function<int(void*, void*)>& fn, void* arg) {
    if (!fn) return kp_fail(KpError::InvalidArgument);
    const std::vector<void*> snapshot = l.items;
    for (void* e : snapshot) fn(arg, e);
    return {};
}
void* op_prg_mem_alloc(std::size_t bytes) { return std::calloc(1, bytes == 0 ? 1 : bytes); }
void* op_prg_mem_realloc(void* p, std::size_t bytes) {
    if (bytes == 0) {
        op_prg_mem_free(p);
        return nullptr;
    }
    return std::realloc(p, bytes);
}
void op_prg_mem_free(void* p) { std::free(p); }
void op_prg_mem_copy(void* dst, const void* src, std::size_t bytes) {
    if (dst && src && bytes) std::memcpy(dst, src, bytes);
}
void* op_prg_mem_copy_create(const void* src, std::size_t bytes) {
    void* p = op_prg_mem_alloc(bytes);
    op_prg_mem_copy(p, src, bytes);
    return p;
}
std::vector<std::string> op_prg_str_decomp(std::string_view s, std::string_view delims) {
    std::vector<std::string> out;
    std::string curw;
    for (char c : s) {
        if (delims.find(c) != std::string_view::npos) {
            if (!curw.empty()) out.push_back(std::move(curw));
            curw.clear();
        } else {
            curw.push_back(c);
        }
    }
    if (!curw.empty()) out.push_back(std::move(curw));
    return out;
}
KpResult<rng::Rng> op_prg_random_gen_create(std::uint64_t seed) { return rng::Rng(seed); }
std::int64_t op_prg_random_integer_gen(rng::Rng& r, std::int64_t limit) {
    if (limit <= 0) return 0;
    return static_cast<std::int64_t>(r.below(static_cast<std::uint64_t>(limit)));
}
KpResult<ProcessorModule::LogHandle> op_prg_log_handle_create(int severity, std::string_view category,
                                                              std::string_view subcategory, int max_entries) {
    NETLAB_KP_CTX(m);
    // `max_entries` used to be discarded here, which gave every handle an unlimited budget and
    // left each model to cap its own output per module -- finding R2. It is now carried on the
    // handle and spent image-wide by `Network::logs()`; 0 still means no limit.
    return ProcessorModule::LogHandle{std::string(category), std::string(subcategory), severity, m->next_log_id(),
                                      max_entries < 0 ? 0 : max_entries};
}
KpStatus op_prg_log_entry_write(const ProcessorModule::LogHandle& h, std::string_view text) {
    NETLAB_KP_CTX(m);
    m->network().log_at(*m, h, m->hname() + " [" + h.category + "/" + h.subcategory + "] " + std::string(text));
    return {};
}
KpStatus op_prg_log_entry_write_t(const ProcessorModule::LogHandle& h, SimTime at, std::string_view text) {
    NETLAB_KP_CTX(m);
    m->network().log(m->hname() + " [" + h.category + "/" + h.subcategory + "] " + std::string(text), m->objid(), at);
    return {};
}
KpStatus op_prg_log_entry_write_options(const ProcessorModule::LogHandle& h, unsigned options,
                                        std::string_view text) {
    NETLAB_KP_CTX(m);
    const std::string node = (options & OPC_LOG_ENTRY_OPTION_NO_NODE) ? std::string{} : m->hname() + " ";
    m->network().log_at(*m, node + "[" + h.category + "/" + h.subcategory + "] " + std::string(text));
    return {};
}
KpStatus op_prg_log_handle_severity_set(ProcessorModule::LogHandle& h, int severity) {
    h.severity = severity;
    return {};
}
KpStatus op_prg_odb_print_major(std::string_view line1, std::string_view line2, std::string_view line3) {
    NETLAB_KP_CTX(m);
    m->network().log_at(*m, m->hname() + ": " + join({line1, line2, line3}));
    return {};
}
KpStatus op_prg_odb_print_minor(std::string_view line1, std::string_view line2, std::string_view line3) {
    NETLAB_KP_CTX(m);
    m->network().log_at(*m, m->hname() + ":   " + join({line1, line2, line3}));
    return {};
}
// Both answer from the network's ODB state, which gates on debug mode first exactly as
// `op_kp_cover.h:1564-1565` gates on `SimE_Debug`. Out of context they answer false rather than
// failing: the reference's are macros that expand to an expression, so there is no call for a
// context to be missing from, and a trace gate is the one predicate a caller cannot check.
bool op_prg_odb_ltrace_active(std::string_view label) {
    ProcessorModule* m = ::netlab::process::kp::cur();
    return m != nullptr && m->network().trace_label_active(label);
}
bool op_prg_odb_trace_active() {
    ProcessorModule* m = ::netlab::process::kp::cur();
    return m != nullptr && m->network().global_trace_active();
}
bool op_prg_odb_pktrace_active(const packet::Packet& pk) { return pk.valid() && pk.tracing(); }
void op_prg_odb_bkpt(std::string_view) {}
KpStatus op_prg_odb_command_register(std::string_view label, std::string_view command, std::string_view help,
                                     std::function<int(std::string_view, void*)> proc, void* state) {
    NETLAB_KP_CTX(m);
    if (command.empty() || !proc) return kp_fail(KpError::InvalidArgument);
    m->network().register_odb_command(std::string(label), std::string(command), std::string(help), std::move(proc),
                                      state);
    return {};
}

// ---- pooled and categorised memory -----------------------------------------------------------
// Both are the reference's INTERFACE over our own allocator rather than its allocator: a block
// comes from, and goes back to, the same place op_prg_mem_alloc's does, so that a model may free a
// pooled block with op_prg_mem_free the way `rip/udp_dgram_sup.ex.c:92` does. What the pool keeps
// is the size class, the name and the live count.
namespace {
struct MemPools {
    struct Pool {
        std::string name;
        std::size_t block_bytes = 0;
        std::size_t blocks = 0;
        std::size_t live = 0;
    };
    std::mutex mu;
    std::vector<Pool> pmo;  // handle id == index + 1
    std::vector<Pool> cmo;
};
MemPools& pools() {
    static MemPools p;
    return p;
}
// Header in front of a categorised block, so that op_prg_cmo_dealloc, which is handed the block
// and not the handle, still knows which category to credit. Sized to max_align_t so the block the
// model gets back is aligned exactly as calloc's would be.
union CmoHeader {
    std::uint32_t id;
    std::max_align_t align;
};
}  // namespace

KpResult<PmoHandle> op_prg_pmo_define(std::string_view name, std::size_t block_bytes, std::size_t blocks) {
    if (block_bytes == 0) return kp_fail(KpError::InvalidArgument);
    MemPools& p = pools();
    std::lock_guard lk(p.mu);
    for (std::size_t i = 0; i < p.pmo.size(); ++i)
        if (p.pmo[i].name == name) return PmoHandle{static_cast<std::uint32_t>(i + 1)};
    p.pmo.push_back(MemPools::Pool{std::string(name), block_bytes, blocks, 0});
    return PmoHandle{static_cast<std::uint32_t>(p.pmo.size())};
}

void* op_prg_pmo_alloc(PmoHandle h) {
    MemPools& p = pools();
    std::size_t bytes = 0;
    {
        std::lock_guard lk(p.mu);
        if (!h.valid() || h.id > p.pmo.size()) return nullptr;
        MemPools::Pool& pool = p.pmo[h.id - 1];
        bytes = pool.block_bytes;
        ++pool.live;
    }
    return op_prg_mem_alloc(bytes);
}

KpResult<CmoHandle> op_prg_cmo_define(std::string_view name) {
    MemPools& p = pools();
    std::lock_guard lk(p.mu);
    for (std::size_t i = 0; i < p.cmo.size(); ++i)
        if (p.cmo[i].name == name) return CmoHandle{static_cast<std::uint32_t>(i + 1)};
    p.cmo.push_back(MemPools::Pool{std::string(name), 0, 0, 0});
    return CmoHandle{static_cast<std::uint32_t>(p.cmo.size())};
}

void* op_prg_cmo_alloc(CmoHandle h, std::size_t bytes) {
    MemPools& p = pools();
    {
        std::lock_guard lk(p.mu);
        if (!h.valid() || h.id > p.cmo.size()) return nullptr;
        ++p.cmo[h.id - 1].live;
    }
    auto* raw = static_cast<CmoHeader*>(op_prg_mem_alloc(sizeof(CmoHeader) + (bytes == 0 ? 1 : bytes)));
    if (raw == nullptr) return nullptr;
    raw->id = h.id;
    return raw + 1;
}

void op_prg_cmo_dealloc(void* ptr) {
    if (ptr == nullptr) return;
    auto* raw = static_cast<CmoHeader*>(ptr) - 1;
    const std::uint32_t id = raw->id;
    MemPools& p = pools();
    {
        std::lock_guard lk(p.mu);
        if (id != 0 && id <= p.cmo.size() && p.cmo[id - 1].live > 0) --p.cmo[id - 1].live;
    }
    op_prg_mem_free(raw);
}

std::size_t op_prg_pmo_live(PmoHandle h) {
    MemPools& p = pools();
    std::lock_guard lk(p.mu);
    return (h.valid() && h.id <= p.pmo.size()) ? p.pmo[h.id - 1].live : 0;
}

std::size_t op_prg_cmo_live(CmoHandle h) {
    MemPools& p = pools();
    std::lock_guard lk(p.mu);
    return (h.valid() && h.id <= p.cmo.size()) ? p.cmo[h.id - 1].live : 0;
}

KpResult<std::vector<std::string>> op_prg_gdf_read(std::string_view file_name,
                                                   const std::vector<std::string>& search_dirs) {
    namespace fs = std::filesystem;
    const fs::path given{std::string(file_name)};
    if (file_name.empty() || given.has_parent_path() || search_dirs.empty()) return op_prg_gdf_read(file_name);
    std::vector<fs::path> names;
    if (given.has_extension()) {
        names.push_back(given);
    } else {
        names.emplace_back(std::string(file_name) + ".gdf");
        names.emplace_back(std::string(file_name) + ".csv");
    }
    for (const std::string& dir : search_dirs) {
        if (dir.empty()) continue;
        for (const fs::path& n : names) {
            const fs::path candidate = fs::path(dir) / n;
            std::error_code ec;
            if (fs::is_regular_file(candidate, ec)) return op_prg_gdf_read(candidate.string());
        }
    }
    return kp_fail(KpError::NotFound);
}

KpResult<std::vector<std::string>> op_prg_gdf_read(std::string_view file_name) {
    std::ifstream in{std::string(file_name)};
    if (!in) return kp_fail(KpError::NotFound);
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;   // blank, as the shipped .gdf separates records
        if (line[first] == '#') continue;           // comment, as its 29-line header is
        out.push_back(line);
    }
    return out;
}
KpStatus op_prg_insert_sorted(List& l, void* elem, const std::function<int(const void*, const void*)>& cmp) {
    return op_prg_list_insert_sorted(l, elem, cmp);
}

// ---- locks -------------------------------------------------------------------------------------

struct Mutex {
    std::recursive_mutex m;
};

namespace {
std::recursive_mutex& global_lock() {
    static std::recursive_mutex m;
    return m;
}
}  // namespace

KpStatus op_prg_mt_global_lock() {
    global_lock().lock();
    return {};
}
KpStatus op_prg_mt_global_unlock() {
    global_lock().unlock();
    return {};
}
KpResult<std::shared_ptr<Mutex>> op_prg_mt_mutex_create() { return std::make_shared<Mutex>(); }
KpStatus op_prg_mt_mutex_lock(Mutex& m) {
    m.m.lock();
    return {};
}
KpStatus op_prg_mt_mutex_unlock(Mutex& m) {
    m.m.unlock();
    return {};
}

// ---- model attributes --------------------------------------------------------------------------

KpResult<AttrValue> op_ima_obj_attr_get(ObjId obj, std::string_view name) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    // A node or link that can fail answers its `condition` from its timeline at the reader's time: the
    // reference's models read it during the run (atm/ams_atm_call_src_v3.pr.c:512,
    // ams_atm_ima_support.ex.c:787). The timeline is fixed before the run (Network::fail), so
    // this is the same in every partition and thread.
    // A fixed node without a timeline answers its own `condition`, enabled when it was given none:
    // every node of the reference has the attribute (oms_failrec_support.ex.c:549 writes it on any
    // node), and until 2026-12-29 the read failed here for one that had never been given it, which
    // the node and link failure probe's twin found (model/tests/test_nlnf_probe.cpp).
    if (name == "condition" && (m->network().condition_has_timeline(obj) ||
                                m->network().object(obj).type == ObjType::Node))
        return AttrValue{static_cast<std::int64_t>(m->condition_seen(obj, m->now()) ? 1 : 0)};
    auto v = m->network().attr(obj, name);
    if (!v) return kp_fail(KpError::NotFound);
    return *v;
}
KpResult<bool> condition_write_agrees(ObjId obj, std::int64_t value) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    const Network& net = m->network();
    // Against the object's state at now, timeline or not: a write that leaves it as it is (a
    // recovery of a node that never failed, say) changes nothing, and is what the pre-run reading
    // of the same schedule skipped.
    const bool agrees = net.condition_at(obj, m->now()) == (value != 0);
    // A write that makes the change the timeline has at this instant is the one whose interrupts
    // the reference runs inside the write: the writer takes none of them (finding K190 (2)).
    if (agrees && net.condition_changes_at(obj, m->now())) m->note_condition_write(obj, m->now());
    return agrees;
}
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, int& out) {
    auto v = op_ima_obj_attr_get(obj, name);
    if (!v) return kp_fail(v.error());
    auto i = attr_as_int(*v);
    if (!i || *i < std::numeric_limits<int>::min() || *i > std::numeric_limits<int>::max()) return kp_fail(KpError::TypeMismatch);
    out = static_cast<int>(*i);
    return {};
}
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, std::int64_t& out) {
    auto v = op_ima_obj_attr_get(obj, name);
    if (!v) return kp_fail(v.error());
    auto i = attr_as_int(*v);
    if (!i) return kp_fail(KpError::TypeMismatch);
    out = *i;
    return {};
}
namespace {
// A string-valued attribute read as a number resolves through the attribute's own symbol list
// first ("Infinity" -> -1.0 for the source's start and stop times).
KpResult<double> attr_number(ProcessorModule& m, ObjId obj, std::string_view name, const AttrValue& v) {
    if (v.index() == 2)
        if (auto sym = m.network().attr_symbol(obj, name, std::get<2>(v))) return *sym;
    auto d = attr_as_double(v);
    if (!d) return kp_fail(KpError::TypeMismatch);
    return *d;
}
}  // namespace

KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, double& out) {
    NETLAB_KP_CTX(m);
    auto v = op_ima_obj_attr_get(obj, name);
    if (!v) return kp_fail(v.error());
    auto d = attr_number(*m, obj, name, *v);
    if (!d) return kp_fail(d.error());
    out = *d;
    return {};
}
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, std::string& out) {
    auto v = op_ima_obj_attr_get(obj, name);
    if (!v) return kp_fail(v.error());
    out = attr_to_string(*v);
    return {};
}
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, ObjId& out) {
    auto v = op_ima_obj_attr_get(obj, name);
    if (!v) return kp_fail(v.error());
    auto o = attr_as_objid(*v);
    if (!o) return kp_fail(KpError::TypeMismatch);
    out = *o;
    return {};
}
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, bool& out) {
    auto v = op_ima_obj_attr_get(obj, name);
    if (!v) return kp_fail(v.error());
    if (v->index() == 2) {
        const std::string s = lower(trim(std::get<2>(*v)));
        if (s == "enabled" || s == "true" || s == "yes" || s == "on" || s == "1") {
            out = true;
            return {};
        }
        if (s == "disabled" || s == "false" || s == "no" || s == "off" || s == "0") {
            out = false;
            return {};
        }
        return kp_fail(KpError::TypeMismatch);
    }
    auto i = attr_as_int(*v);
    if (!i) return kp_fail(KpError::TypeMismatch);
    out = *i != 0;
    return {};
}
KpResult<double> op_ima_obj_attr_get_dbl(ObjId obj, std::string_view name) {
    NETLAB_KP_CTX(m);
    auto v = op_ima_obj_attr_get(obj, name);
    if (!v) return kp_fail(v.error());
    return attr_number(*m, obj, name, *v);
}
KpResult<std::int32_t> op_ima_obj_attr_get_int32(ObjId obj, std::string_view name) {
    int i = 0;
    if (auto r = op_ima_obj_attr_get(obj, name, i); !r) return kp_fail(r.error());
    return i;
}
KpResult<std::string> op_ima_obj_attr_get_str(ObjId obj, std::string_view name) {
    std::string s;
    if (auto r = op_ima_obj_attr_get(obj, name, s); !r) return kp_fail(r.error());
    return s;
}
KpResult<ObjId> op_ima_obj_attr_get_objid(ObjId obj, std::string_view name) {
    ObjId o = kInvalidObjId;
    if (auto r = op_ima_obj_attr_get(obj, name, o); !r) return kp_fail(r.error());
    return o;
}
KpResult<bool> op_ima_obj_attr_get_toggle(ObjId obj, std::string_view name) {
    bool b = false;
    if (auto r = op_ima_obj_attr_get(obj, name, b); !r) return kp_fail(r.error());
    return b;
}
KpStatus op_ima_obj_attr_set(ObjId obj, std::string_view name, AttrValue v) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj) || name.empty()) return kp_fail(KpError::InvalidObject);
    // A write during the run of an object a process of another partition has already read is
    // refused (finding K50, Network::note_runtime_write); any other write is recorded, so that
    // such a read is refused from now on.
    if (!m->network().note_runtime_write(obj)) return kp_fail(KpError::CrossPartition);
    m->network().set_attr(obj, name, std::move(v));
    return {};
}
KpStatus own_fail_mode_set(ObjId module, bool recovery, FailMode mode) {
    NETLAB_KP_CTX(m);
    if (module != m->objid()) return kp_fail(KpError::Unimplemented);
    return m->network().set_fail_mode(module, recovery, mode);
}
KpStatus op_ima_obj_attr_set_dbl(ObjId obj, std::string_view name, double v) { return op_ima_obj_attr_set(obj, name, AttrValue{v}); }
KpStatus op_ima_obj_attr_set_str(ObjId obj, std::string_view name, std::string v) {
    return op_ima_obj_attr_set(obj, name, AttrValue{std::move(v)});
}
KpResult<bool> op_ima_obj_attr_exists(ObjId obj, std::string_view name) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    return m->network().attr_exists(obj, name);
}
KpResult<AttrValue> op_ima_sim_attr_get(std::string_view name) {
    NETLAB_KP_CTX(m);
    auto v = m->network().sim_attr(name);
    if (!v) return kp_fail(KpError::NotFound);
    return *v;
}
KpStatus op_ima_sim_attr_get(std::string_view name, int& out) {
    auto v = op_ima_sim_attr_get(name);
    if (!v) return kp_fail(v.error());
    auto i = attr_as_int(*v);
    if (!i || *i < std::numeric_limits<int>::min() || *i > std::numeric_limits<int>::max()) return kp_fail(KpError::TypeMismatch);
    out = static_cast<int>(*i);
    return {};
}
KpStatus op_ima_sim_attr_get(std::string_view name, double& out) {
    auto v = op_ima_sim_attr_get(name);
    if (!v) return kp_fail(v.error());
    auto d = attr_as_double(*v);
    if (!d) return kp_fail(KpError::TypeMismatch);
    out = *d;
    return {};
}
KpStatus op_ima_sim_attr_get(std::string_view name, std::string& out) {
    auto v = op_ima_sim_attr_get(name);
    if (!v) return kp_fail(v.error());
    out = attr_to_string(*v);
    return {};
}
KpResult<std::int32_t> op_ima_sim_attr_get_int32(std::string_view name) {
    int i = 0;
    if (auto r = op_ima_sim_attr_get(name, i); !r) return kp_fail(r.error());
    return i;
}
KpResult<std::string> op_ima_sim_attr_get_str(std::string_view name) {
    std::string s;
    if (auto r = op_ima_sim_attr_get(name, s); !r) return kp_fail(r.error());
    return s;
}
KpResult<bool> op_ima_sim_attr_exists(std::string_view name) {
    NETLAB_KP_CTX(m);
    return m->network().sim_attr(name).has_value();
}
KpResult<double> op_ima_sim_attr_get_dbl(std::string_view name) {
    auto v = op_ima_sim_attr_get(name);
    if (!v) return kp_fail(v.error());
    auto d = attr_as_double(*v);
    if (!d) return kp_fail(KpError::TypeMismatch);
    return *d;
}
KpStatus op_ima_obj_attr_get_color() { return kp_fail(KpError::Unimplemented); }
KpResult<std::string> op_ima_obj_hname_get(ObjId obj) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    return m->network().hname(obj);
}
namespace {
// An attribute of `obj`, or of the nearest ancestor that declares it. op_ima_obj_pos_get searches
// upwards because a module's position is its node's.
std::optional<AttrValue> attr_inherited(Network& net, ObjId obj, std::string_view name) {
    for (ObjId o = obj; o != kInvalidObjId && net.valid(o); o = net.object(o).parent)
        if (auto v = net.attr(o, name)) return v;
    return std::nullopt;
}
double attr_number(Network& net, ObjId obj, std::string_view name) {
    auto v = attr_inherited(net, obj, name);
    if (!v) return 0.0;
    if (v->index() == 0) return static_cast<double>(std::get<0>(*v));
    if (v->index() == 1) return std::get<1>(*v);
    return 0.0;
}
}  // namespace

KpResult<ObjPos> op_ima_obj_pos_get(ObjId obj) {
    NETLAB_KP_CTX(m);
    Network& net = m->network();
    if (!net.valid(obj)) return kp_fail(KpError::InvalidObject);
    ObjPos p;
    p.latitude = attr_number(net, obj, "latitude");
    p.longitude = attr_number(net, obj, "longitude");
    p.altitude = attr_number(net, obj, "altitude");
    p.x = attr_number(net, obj, "x position");
    p.y = attr_number(net, obj, "y position");
    p.z = p.altitude;
    return p;
}
KpStatus op_ima_obj_pos_notification_register() { return kp_fail(KpError::Unimplemented); }
KpStatus op_ima_obj_command(ObjId obj, std::string_view command) {
    NETLAB_KP_CTX(m);
    const auto target = m->network().command(obj, command);
    if (!target) return kp_fail(KpError::NotFound);
    return m->force_remote(target->second, target->first);
}
KpStatus op_ima_obj_event_notify() { return kp_fail(KpError::Unimplemented); }
KpResult<void*> op_ima_obj_state_get(ObjId obj) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    return m->network().object_state(obj);
}
KpStatus op_ima_obj_state_set(ObjId obj, void* state) {
    NETLAB_KP_CTX(m);
    return m->network().set_object_state(obj, state);
}
KpResult<void*> op_ima_obj_svar_get(ObjId module, std::string_view name) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, module);
    if (!o) return kp_fail(o.error());
    Process* p = (*o)->process((*o)->root());
    if (!p) return kp_fail(KpError::InvalidProcess);
    void* v = p->svar(name);
    if (v == nullptr) return kp_fail(KpError::NotFound);
    return v;
}
KpResult<SelfdescCharacteristic> op_ima_obj_selfdesc_characteristic_get(ObjId obj, std::string_view characteristic) {
    NETLAB_KP_CTX(m);
    Network& net = m->network();
    if (!net.valid(obj)) return kp_fail(KpError::InvalidObject);
    const Object& o = net.object(obj);
    if (o.type != ObjType::Node) return kp_fail(KpError::Unimplemented);
    for (const auto& c : o.selfdesc)
        if (c.name == characteristic) return c;
    return kp_fail(KpError::NotFound);
}

// ---- ids / topology ----------------------------------------------------------------------------

KpResult<ObjId> op_id_self() {
    NETLAB_KP_CTX(m);
    return m->objid();
}
KpResult<ObjId> op_id_parent(ObjId obj) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    const ObjId p = m->network().object(obj).parent;
    if (p == kInvalidObjId) return kp_fail(KpError::NotFound);
    return p;
}
KpResult<ObjType> op_id_to_type(ObjId obj) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    return m->network().object(obj).type;
}
// The type may be a metatype, as in op_topo_child: oms_failrec_support.ex.c:238 and :1026 and
// oms_tan.ex.c:493 look nodes and links up by OPC_OBJMTYPE_NODE / OPC_OBJMTYPE_LINK. Until
// 2026-12-23 this compared the type exactly, so every such lookup answered NotFound; the first
// child of that name whose type the metatype covers is the answer, as for an exact type.
KpResult<ObjId> op_id_from_name(ObjId parent, ObjType type, std::string_view name) {
    NETLAB_KP_CTX(m);
    const Network& net = m->network();
    if (!net.valid(parent)) return kp_fail(KpError::NotFound);
    for (ObjId c : net.object(parent).children)
        if (matches(net.object(c).type, type) && net.object(c).name == name) return c;
    return kp_fail(KpError::NotFound);
}
KpResult<bool> op_id_check(ObjId obj) {
    NETLAB_KP_CTX(m);
    return m->network().valid(obj);
}
KpResult<ObjId> op_topo_parent(ObjId obj) { return op_id_parent(obj); }
KpResult<ObjId> op_topo_child(ObjId parent, ObjType type, int index) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(parent) || index < 0) return kp_fail(KpError::InvalidObject);
    int n = 0;
    for (ObjId c : m->network().object(parent).children) {
        if (!matches(m->network().object(c).type, type)) continue;
        if (n == index) return c;
        ++n;
    }
    return kp_fail(KpError::NotFound);
}
KpResult<int> op_topo_child_count(ObjId parent, ObjType type) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(parent)) return kp_fail(KpError::InvalidObject);
    int n = 0;
    for (ObjId c : m->network().object(parent).children)
        if (matches(m->network().object(c).type, type)) ++n;
    return n;
}
// Any object and any type or meta type since finding K43; Network::associations holds the table.
KpResult<std::vector<ObjId>> op_radio_txch_rxgroup_get(ObjId txch) {
    NETLAB_KP_CTX(m);
    RadioService* r = m->network().radio_service();
    if (r == nullptr) return kp_fail(KpError::NotFound);
    return r->rxgroup_get(txch, m->now());
}
KpStatus op_radio_txch_rxgroup_set(ObjId txch, const std::vector<ObjId>& rxchs) {
    NETLAB_KP_CTX(m);
    RadioService* r = m->network().radio_service();
    if (r == nullptr) return kp_fail(KpError::NotFound);
    return r->rxgroup_set(txch, rxchs);
}
KpResult<double> op_td_get_dbl(const packet::Packet& pk, int attr) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    const auto& t = pk.attrs().tda;
    if (attr < 0 || static_cast<std::size_t>(attr) >= t.size() || std::isnan(t[static_cast<std::size_t>(attr)]))
        return kp_fail(KpError::NotFound);
    return t[static_cast<std::size_t>(attr)];
}
KpResult<std::int64_t> op_td_get_int(const packet::Packet& pk, int attr) {
    auto v = op_td_get_dbl(pk, attr);
    if (!v) return kp_fail(v.error());
    return static_cast<std::int64_t>(*v);
}
KpResult<bool> op_td_is_set(const packet::Packet& pk, int attr) {
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    return op_td_get_dbl(pk, attr).has_value();
}
KpStatus op_td_set_dbl(packet::Packet& pk, int attr, double v) {
    if (!pk.valid() || attr < 0 || attr > kTdaRaMaxIndex) return kp_fail(KpError::InvalidArgument);
    auto& t = pk.attrs_mut().tda;
    if (t.size() <= static_cast<std::size_t>(kTdaRaMaxIndex))
        t.resize(static_cast<std::size_t>(kTdaRaMaxIndex) + 1, std::numeric_limits<double>::quiet_NaN());
    t[static_cast<std::size_t>(attr)] = v;
    return {};
}
KpStatus op_td_set_int(packet::Packet& pk, int attr, std::int64_t v) {
    return op_td_set_dbl(pk, attr, static_cast<double>(v));
}

KpResult<ObjId> op_topo_assoc(ObjId obj, TopoAssoc assoc, ObjType type, int index) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    auto v = m->network().associations(obj, assoc, type);
    if (index < 0 || static_cast<std::size_t>(index) >= v.size()) return kp_fail(KpError::NotFound);
    return v[static_cast<std::size_t>(index)];
}
KpResult<int> op_topo_assoc_count(ObjId obj, TopoAssoc assoc, ObjType type) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    return static_cast<int>(m->network().associations(obj, assoc, type).size());
}
KpResult<bool> object_in_callers_partition(ObjId obj) {
    NETLAB_KP_CTX(m);
    const Network& net = m->network();
    if (!net.valid(obj)) return kp_fail(KpError::InvalidObject);
    for (ObjId o = obj; net.valid(o); o = net.object(o).parent) {
        if (matches(net.object(o).type, ObjType::MetaNode)) return net.partition_of_node(o) == m->partition();
        if (net.object(o).parent == o) break;
    }
    return true;
}
KpResult<bool> shared_state_use_allowed(std::string_view name, bool write) {
    NETLAB_KP_CTX(m);
    return m->network().note_shared_state_use(name, m->partition(), write);
}
KpResult<bool> attr_write_allowed(ObjId obj) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(obj)) return kp_fail(KpError::InvalidObject);
    return m->network().note_runtime_write(obj);
}
KpResult<bool> attr_read_allowed(ObjId obj) {
    NETLAB_KP_CTX(m);
    auto mine = object_in_callers_partition(obj);
    if (!mine) return std::unexpected(mine.error());
    if (*mine) return true;
    return m->network().note_foreign_read(obj);
}
KpResult<std::vector<ObjId>> topo_connecting(ObjId from, ObjId to, ObjType type) {
    NETLAB_KP_CTX(m);
    if (!m->network().valid(from) || !m->network().valid(to)) return kp_fail(KpError::InvalidObject);
    return m->network().connections(from, to, type);
}
KpResult<ObjId> op_topo_connect(ObjId stream_or_wire, ObjId module) {
    NETLAB_KP_CTX(m);
    ObjId from = kInvalidObjId, to = kInvalidObjId;
    if (const auto* s = m->network().stream(stream_or_wire)) {
        from = s->from;
        to = s->to;
    } else if (const auto* w = m->network().statwire(stream_or_wire)) {
        from = w->from;
        to = w->to;
    } else {
        return kp_fail(KpError::InvalidObject);
    }
    if (from == module) return to;
    if (to == module) return from;
    return kp_fail(KpError::InvalidArgument);
}
KpResult<int> op_topo_connect_count(ObjId stream_or_wire) {
    NETLAB_KP_CTX(m);
    if (m->network().stream(stream_or_wire) || m->network().statwire(stream_or_wire)) return 1;
    return kp_fail(KpError::InvalidObject);
}
KpResult<ObjId> op_topo_object(ObjType type, int index) {
    NETLAB_KP_CTX(m);
    auto v = m->network().objects_of(type);
    if (index < 0 || static_cast<std::size_t>(index) >= v.size()) return kp_fail(KpError::NotFound);
    return v[static_cast<std::size_t>(index)];
}
KpResult<int> op_topo_object_count(ObjType type) {
    NETLAB_KP_CTX(m);
    return static_cast<int>(m->network().objects_of(type).size());
}

// ---- processes -------------------------------------------------------------------------------

KpResult<ProHandle> op_pro_create(std::string_view model, void* parmem) {
    NETLAB_KP_CTX(m);
    const ProHandle parent = m->current() ? m->current()->self() : m->root();
    return m->create_process(model, parmem, parent);
}
KpStatus op_pro_invoke(ProHandle h, void* argmem) {
    NETLAB_KP_CTX(m);
    return m->invoke(h, argmem);
}
KpStatus op_pro_destroy(ProHandle h) {
    NETLAB_KP_CTX(m);
    return m->destroy_process(h);
}
KpStatus op_pro_destroy_options(ProHandle h, int /*options*/) { return op_pro_destroy(h); }
KpResult<ProHandle> op_pro_self() {
    NETLAB_KP_CTX(m);
    auto p = current_process(m);
    if (!p) return kp_fail(p.error());
    return (*p)->self();
}
KpResult<ProId> op_pro_id(ProHandle h) {
    if (!h.valid()) return kp_fail(KpError::InvalidProcess);
    return (static_cast<ProId>(h.module) << 20) | static_cast<ProId>(h.slot);
}
KpResult<ProHandle> op_pro_parent(ProHandle h) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, h.module);
    if (!o) return kp_fail(o.error());
    const Process* p = (*o)->process(h);
    if (!p) return kp_fail(KpError::InvalidProcess);
    return p->parent();
}
KpResult<ProHandle> op_pro_root(ProHandle h) {
    NETLAB_KP_CTX(m);
    ProcessorModule* o = m->network().module(h.module);
    if (!o) return kp_fail(KpError::InvalidProcess);
    return o->root();
}
bool op_pro_valid(ProHandle h) {
    ProcessorModule* m = cur();
    if (!m || !h.valid()) return false;
    auto o = module_same_partition(m, h.module);
    if (!o) return false;
    return (*o)->valid(h);
}
bool op_pro_equal(ProHandle a, ProHandle b) { return a == b; }
KpResult<ProHandle> op_pro_invoker(ProHandle h, InvokeMode* mode) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, h.module);
    if (!o) return kp_fail(o.error());
    const Process* p = (*o)->process(h);
    if (!p) return kp_fail(KpError::InvalidProcess);
    if (mode) *mode = p->invoke_mode();
    return p->invoker();
}
KpResult<void*> op_pro_argmem_access() {
    NETLAB_KP_CTX(m);
    auto p = current_process(m);
    if (!p) return kp_fail(p.error());
    return (*p)->argmem();
}
KpResult<void*> op_pro_parmem_access() {
    NETLAB_KP_CTX(m);
    auto p = current_process(m);
    if (!p) return kp_fail(p.error());
    return (*p)->parmem();
}
KpStatus op_pro_modmem_install(void* mem) {
    NETLAB_KP_CTX(m);
    m->set_modmem(mem);
    return {};
}
KpResult<void*> op_pro_modmem_access() {
    NETLAB_KP_CTX(m);
    return m->modmem();
}
KpResult<ObjId> op_pro_mod_objid(ProHandle h) {
    NETLAB_KP_CTX(m);
    if (!h.valid() || !m->network().module(h.module)) return kp_fail(KpError::InvalidProcess);
    return h.module;
}
KpStatus op_pro_tag_set(ProHandle h, std::string_view tag) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, h.module);
    if (!o) return kp_fail(o.error());
    Process* p = (*o)->process(h);
    if (!p) return kp_fail(KpError::InvalidProcess);
    p->set_tag(std::string(tag));
    return {};
}
KpResult<void*> op_pro_svar_get(ProHandle h, std::string_view name) {
    NETLAB_KP_CTX(m);
    auto o = module_same_partition(m, h.module);
    if (!o) return kp_fail(o.error());
    Process* p = (*o)->process(h);
    if (!p) return kp_fail(KpError::InvalidProcess);
    void* v = p->svar(name);
    if (v == nullptr) return kp_fail(KpError::NotFound);
    return v;
}
KpStatus op_pro_registry_register(std::string_view name) {
    NETLAB_KP_CTX(m);
    auto p = current_process(m);
    if (!p) return kp_fail(p.error());
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    m->network().registry().register_process(m->node(), m->objid(), (*p)->self(), std::string(name));
    return {};
}
KpStatus op_pro_registry_attr_set(ProHandle h, std::string_view attr, AttrValue v) {
    NETLAB_KP_CTX(m);
    if (!m->network().registry().set_attr(h, attr, std::move(v))) return kp_fail(KpError::NotFound);
    return {};
}
KpResult<AttrValue> op_pro_registry_attr_get(ProHandle h, std::string_view attr) {
    NETLAB_KP_CTX(m);
    auto v = m->network().registry().get_attr(h, attr);
    if (!v) return kp_fail(KpError::NotFound);
    return *v;
}
KpResult<std::vector<ProHandle>> op_pro_registry_discover(std::string_view name,
                                                          const std::vector<std::pair<std::string, AttrValue>>& match) {
    NETLAB_KP_CTX(m);
    return m->network().registry().discover(kInvalidObjId, name, match);
}

}  // namespace netlab::process::kp

namespace netlab::process::oms {

using kp::op_kp_module;

namespace {
ProcessorModule* omscur() { return detail::current_module(); }
}  // namespace

KpResult<ProHandle> oms_pr_process_register(ObjId node, ObjId module_id, ProHandle h, std::string_view name) {
    ProcessorModule* m = omscur();
    if (!m) return kp_fail(KpError::NoContext);
    if (name.empty() || !h.valid()) return kp_fail(KpError::InvalidArgument);
    if (!m->network().valid(node) || !m->network().valid(module_id)) return kp_fail(KpError::InvalidObject);
    m->network().registry().register_process(node, module_id, h, std::string(name));
    // The reference's utilities/oms/oms_pr.ex.c:129-134 sets four attributes on every record it
    // creates, and the reference's models read them back from records that are not their own:
    // eth_mac_v2 asks the `arp` record it discovers for its "module objid"
    // (refport/ref/src/eth_mac_v2.pr.c:946-951) and ends the run when it is not there. The
    // registry keeps node, module and name as members of the record, so until 2026-12-23 a record a
    // native model registered had none of the four as attributes, and the reference's coax MAC
    // could not find this product's ARP. Three are set here, as refport's oms_pr_process_register
    // sets them for reference callers; "process handle" is not, there or here: a Prohandle is not
    // an attribute value of this registry.
    auto& reg = m->network().registry();
    (void)reg.set_attr(h, "node objid", AttrValue{node});
    (void)reg.set_attr(h, "module objid", AttrValue{module_id});
    (void)reg.set_attr(h, "process name", AttrValue{std::string(name)});
    return h;
}

KpResult<std::vector<ProHandle>> oms_pr_process_discover(ObjId neighbour, std::string_view name,
                                                         const std::vector<std::pair<std::string, AttrValue>>& match) {
    ProcessorModule* m = omscur();
    if (!m) return kp_fail(KpError::NoContext);
    if (neighbour != kInvalidObjId && !m->network().valid(neighbour)) return kp_fail(KpError::InvalidObject);
    return m->network().registry().discover(neighbour, name, match);
}

KpStatus oms_pr_attr_set(ProHandle h, std::string_view attr, AttrValue v) {
    ProcessorModule* m = omscur();
    if (!m) return kp_fail(KpError::NoContext);
    if (!m->network().registry().set_attr(h, attr, std::move(v))) return kp_fail(KpError::NotFound);
    return {};
}

KpResult<const MacAddressTable*> oms_aa_mac_address_table() {
    ProcessorModule* m = omscur();
    if (!m) return kp_fail(KpError::NoContext);
    return &m->network().mac_addresses();
}

KpResult<AttrValue> oms_pr_attr_get(ProHandle h, std::string_view attr, PrAttrType type) {
    ProcessorModule* m = omscur();
    if (!m) return kp_fail(KpError::NoContext);
    if (type == PrAttrType::StringList) return kp_fail(KpError::Unimplemented);
    auto v = m->network().registry().get_attr(h, attr);
    if (!v) return kp_fail(KpError::NotFound);
    switch (type) {
        case PrAttrType::String:
            if (v->index() != 2) return kp_fail(KpError::TypeMismatch);
            break;
        case PrAttrType::Objid:
        case PrAttrType::Prohandle:
        case PrAttrType::Pointer:
            if (v->index() != 3 && v->index() != 0) return kp_fail(KpError::TypeMismatch);
            break;
        case PrAttrType::Number:
            if (v->index() != 1 && v->index() != 0) return kp_fail(KpError::TypeMismatch);
            break;
        case PrAttrType::Int32:
        case PrAttrType::Int64:
            if (v->index() != 0) return kp_fail(KpError::TypeMismatch);
            break;
        default: break;  // Invalid = no type check
    }
    return *v;
}

namespace {
// The partition test of the pointer rule in kp.hpp. NotFound for a handle nobody registered.
KpStatus pr_same_partition(ProcessorModule& m, ProHandle h) {
    auto e = m.network().registry().entry(h);
    if (!e) return kp_fail(KpError::NotFound);
    if (m.network().partition_of_node(e->node) != m.partition()) return kp_fail(KpError::CrossPartition);
    return {};
}
}  // namespace

KpStatus oms_pr_pointer_set(ProHandle h, std::string_view attr, void* p) {
    ProcessorModule* m = omscur();
    if (!m) return kp_fail(KpError::NoContext);
    if (attr.empty()) return kp_fail(KpError::InvalidArgument);
    if (auto ok = pr_same_partition(*m, h); !ok) return ok;
    if (!m->network().registry().set_pointer(h, attr, p)) return kp_fail(KpError::NotFound);
    return {};
}

KpResult<void*> oms_pr_pointer_get(ProHandle h, std::string_view attr) {
    ProcessorModule* m = omscur();
    if (!m) return kp_fail(KpError::NoContext);
    if (auto ok = pr_same_partition(*m, h); !ok) return std::unexpected(ok.error());
    auto v = m->network().registry().get_pointer(h, attr);
    if (!v) return kp_fail(m->network().registry().get_attr(h, attr) ? KpError::TypeMismatch : KpError::NotFound);
    return *v;
}

KpStatus oms_pr_print_registry(ObjId node) {
    ProcessorModule* m = omscur();
    if (!m) return kp_fail(KpError::NoContext);
    for (const ProcessRegistry::Entry& e : m->network().registry().entries_of(node))
        m->network().log_at(*m, "registry: " + m->network().hname(e.module) + " '" + e.name + "' pro " +
                                   std::to_string(e.handle.slot));
    return {};
}

}  // namespace netlab::process::oms

namespace netlab::process::kp {

// ---- distributions ---------------------------------------------------------------------------

KpResult<rng::Distribution> op_dist_load(std::string_view name, double a, double b) {
    const std::string n = lower(trim(name));
    rng::PdfSpec spec;
    if (n == "constant") {
        spec.name = "constant";
        spec.params = {a};
    } else if (n == "uniform") {
        spec.name = "uniform";
        spec.params = {a, b};
    } else if (n == "uniform_int") {
        spec.name = "uniform_int";
        spec.params = {a, b};
    } else if (n == "exponential" && a == 0.0) {
        // Finding W34: the reference accepts a zero mean. Its example network WLAN/PCF_vs_DCF
        // loads "exponential (0)" at initialisation (traf_gen/bursty_source.pr.c:193) through
        // oms_dist_load_from_string, which ends the run on a nil handle (oms_dist_support.ex.c
        // :239-246), and every run of the reference's capture of it ran its minute. netlab::rng
        // refuses a non-positive mean as its own contract (rng/src/pdf_spec.cpp), so the
        // distribution a zero mean degenerates to is loaded here instead: a constant 0, with the
        // exponential's mean and variance, 0 and 0. What the reference draws from it is not
        // readable from the extraction; -0 * log(u) is 0, and the capture's access point sends.
        spec.name = "constant";
        spec.params = {0.0};
    } else if (n == "exponential") {
        spec.name = "exponential";
        spec.params = {a};
    } else if (n == "normal" || n == "fast_normal") {
        if (b < 0) return kp_fail(KpError::InvalidArgument);
        spec.name = "normal";
        spec.params = {a, std::sqrt(b)};
    } else if (n == "lognormal") {
        // OPNET's two arguments are the mean and variance OF THE OUTCOME, not of the underlying
        // normal. `base/dist_source.pr.m:9` names the distribution `lognormal (mean, variance)`,
        // `oms_dist_support.ex.c:1087-1103` converts the pair, and `oms_bkg_util.ex.c:447-449`
        // passes `(est_job_work_mean, stddev * stddev)` of the outcome, which settles it.
        //
        // `netlab::rng`'s own `lognormal(mu, sigma)` is parameterised by the underlying normal
        // (sim/docs/rng.md), so this is where the conversion belongs. Until 2026-12-18 the pair
        // was passed through as `{a, sqrt(b)}` -- finding N1 -- and `lognormal(1, 1)` had an
        // outcome mean of 4.48169 instead of 1, `lognormal(0.01, 0.0001)` one of 1.0101 instead
        // of 0.01. A factor of 101 on anything configured as a lognormal.
        if (b < 0) return kp_fail(KpError::InvalidArgument);
        // `log(a)` of a negative mean is NaN. The reference does not guard it and would produce
        // one; we refuse the load, consistently with the `b < 0` test above, which the reference
        // does not have either (its `sqrt` of a negative variance is equally a NaN). A NaN that
        // reaches a packet size or a schedule time is worse than a refused load.
        if (a < 0) return kp_fail(KpError::InvalidArgument);
        double mu = 0.0;
        double sigma = 0.0;
        if (a != 0.0) {
            const double normal_variance = std::log(1.0 + b / (a * a));
            sigma = std::sqrt(normal_variance);
            mu = std::log(a) - normal_variance / 2.0;
        }
        // A mean of exactly zero takes the reference's own special case
        // (oms_dist_support.ex.c:1088-1092): both parameters become 0, so every outcome is
        // exp(0) = 1, not 0. Reproduced rather than corrected -- it is what the reference does.
        spec.name = "lognormal";
        spec.params = {mu, sigma};
    } else if (n == "gamma") {
        spec.name = "gamma";
        spec.params = {b, a};  // OPNET (scale, shape) -> ours (shape, scale)
    } else if (n == "erlang") {
        // Finding N8, MEASURED against the reference 2026-12-20 after being decided the wrong way
        // on the same day. The reference states erlang's two arguments twice and the two
        // statements disagree on BOTH of them:
        //
        //   base/dist_source.pr.m (the Distribution Parameters enumeration, and the same string
        //       in every model that inherits it) says `erlang (scale, shape)`;
        //   oms_dist_support.ex.c:919-922 returns `arg1` as the mean and :989-995 returns
        //       `arg1 * arg1 / arg0` as the variance, which hold only if arg0 is the shape and
        //       arg1 the mean.
        //
        // The two helpers are WRONG. `op_dist_outcome` on a handle loaded from the string
        // `erlang (4, 3)` has a measured mean of 12.093 and variance of 47.81 over 8269 draws,
        // against 12 and 48 for shape 3 / scale 4 -- the attribute string's reading -- and 3 and
        // 2.25 for the helpers'. `erlang (1, 5)` settles it on the variance alone, where the two
        // readings share a mean of 5: measured 4.9872 over 20052 draws, against 5 for shape 5 /
        // scale 1 and 25 for shape 1 / mean 5. See the N8 entry in sim/docs/reference-findings.md
        // for the fourth case and the `exponential (7)` control.
        //
        // So arg0 is the SCALE and arg1 the SHAPE, and this mapping is the one that stood here
        // before 2026-12-20. The shape is the one that must be a whole number of stages, and
        // `Distribution::create` is what rejects a fractional one; arg0 may be fractional.
        spec.name = "erlang";
        spec.params = {b, a};  // OPNET (scale, shape) -> ours (k, scale)
    } else if (n == "weibull") {
        spec.name = "weibull";
        spec.params = {a, b};
    } else if (n == "pareto") {
        spec.name = "pareto";
        spec.params = {b, a};  // OPNET (location, shape) -> ours (shape, scale)
    } else if (n == "triangular") {
        spec.name = "triangular";
        spec.params = {a, (a + b) / 2, b};
    } else if (n == "poisson") {
        spec.name = "poisson";
        spec.params = {a};
    } else if (n == "binomial") {
        spec.name = "binomial";
        spec.params = {a, b};
    } else if (n == "bernoulli") {
        spec.name = "bernoulli";
        spec.params = {a};
    } else if (n == "geometric") {
        spec.name = "geometric";
        spec.params = {a};
    } else if (n == "chi_square") {
        // Finding N9. `base/dist_source.pr.m` names it `chi_square (mean)`, and
        // `oms_dist_mean_compute:883-886` / `oms_dist_variance_compute:950-953` return `arg0` and
        // `2 * arg0` -- the moments of a chi-square with `arg0` degrees of freedom. So the single
        // argument is the number of degrees of freedom, which is also the mean, and no conversion
        // is needed.
        spec.name = "chi_square";
        spec.params = {a};
    } else if (n == "extreme") {
        spec.name = "extreme";
        spec.params = {a, b};  // `extreme (location, scale)`, our order
    } else if (n == "laplace") {
        spec.name = "laplace";
        spec.params = {a, b};  // `laplace (mean, scale)`; the mean IS the location
    } else if (n == "logistic") {
        spec.name = "logistic";
        spec.params = {a, b};  // `logistic (mean, scale)`; the mean IS the location
    } else if (n == "power function" || n == "power_function" || n == "powerfunction") {
        // `powerfunction` is the name the reference's installation gives the file
        // (14.5.A\sys\utilities\powerfunction.pd.s, measured 2026-12-23 from the VM image), and so
        // the one oms_dist_load hands to op_dist_load (refport/src/prg_c_shim.cpp,
        // prg_tfile_name_list_get).
        spec.name = "power_function";
        spec.params = {a, b};  // `power function (shape, scale)`, our order
    } else if (n == "rayleigh") {
        // `rayleigh (mean)`. The Rayleigh has one parameter, sigma, and its mean is
        // sigma*sqrt(pi/2), so OPNET's argument is not the parameter -- it is the mean, the way
        // `normal`'s second argument is the variance rather than the standard deviation. Our
        // `rayleigh(sigma)` therefore takes mean*sqrt(2/pi).
        if (!(a > 0)) return kp_fail(KpError::InvalidArgument);
        spec.name = "rayleigh";
        spec.params = {a * std::sqrt(2.0 / std::numbers::pi)};
    } else if (n == "scripted") {
        // `scripted (filename)` cannot arrive through this entry point at all: its argument is a
        // file name, and the reference intercepts the name in `oms_dist_load_from_string` /
        // `oms_dist_scaled_load_from_string` (oms_dist_support.ex.c:297-309) and routes it to
        // `oms_dist_load_from_file`, which never reaches `oms_dist_load`. `netlab::rng` has the
        // playback itself (`scripted(v0,v1,...)`, finding N9), and the file form is read by
        // load_scripted below through `op_prg_gdf_read`, never here. Refusing is
        // closer than silently constructing a one-entry table out of a file name read as a
        // number, which is what the `constant` fallback below would otherwise do.
        return kp_fail(KpError::Unimplemented);
    } else if (n == "unset") {
        // The reference tests for "unset" before loading anything and yields a nil handle, which
        // its callers turn into `op_sim_end` (oms_dist_support.ex.c:176-181, :236-246). It is the
        // one name that is NOT absorbed by the constant fallback below.
        return kp_fail(KpError::InvalidArgument);
    } else {
        // An unrecognised NAME is not an error in the reference: `oms_dist_load` falls back to
        // `constant (arg0)`, says so with `op_sim_message`, and the run continues
        // (oms_dist_support.ex.c:584-612). Finding N7. Until 2026-12-20 this returned
        // InvalidArgument, which `DistAttr::load` then turned into "this attribute has no
        // distribution" -- so `gauss(0,1)` or `chi_square(5)` silently produced no traffic at all
        // instead of a constant stream, and the run completed looking healthy. (`chi_square` is
        // no longer an example of that: finding N9 added it and the five other missing OPNET
        // names above. What still reaches this arm is a name OPNET does not have either, and
        // `smoothed pareto` / `oms_pareto`, which are custom names registered by
        // `oms_dist_load:588-598` rather than predefined distributions.)
        //
        // No draw is consumed by the fallback, and `constant` consumes none when sampled either,
        // so a scenario that reaches it keeps every other stream where it was.
        if (op_kp_in_context())
            (void)op_sim_message("unable to load distribution \"" + std::string(trim(name)) + "\"",
                                 "loading constant (" + std::to_string(a) + ") instead");
        spec.name = "constant";
        spec.params = {a};
    }
    auto d = rng::Distribution::create(spec);
    if (!d) return kp_fail(KpError::InvalidArgument);
    return *d;
}

namespace {
// The common half of `oms_dist_load_from_string` and `oms_dist_scaled_load_from_string`
// (oms_dist_support.ex.c:120-250 and :253-378): split "name (arg0, arg1)" into a name and up to
// two numbers. `count` reports how many arguments the string actually carried, which the scaled
// form needs -- the reference scales arg1 of a `uniform` only when there IS an arg1.
struct DistString {
    std::string_view name;
    double arg[2] = {0, 0};
    int count = 0;
};

KpResult<DistString> split_dist_string(std::string_view text) {
    const std::string_view s = trim(text);
    // `prg_str_decomp (dist_string, "(,)")` (oms_dist_support.ex.c:142) treats '(', ',' and ')'
    // alike as separators and requires none of them. Three consequences this port now reproduces
    // (finding N7, item 3):
    //  * A string with NO parentheses decomposes to ONE token -- the name. `dist_arg_count` is then
    //    0, so `dist_arg0_string` and `dist_arg1_string` stay at their initialiser "" (`:259-260`),
    //    the placeholder test at `:215-219` lets "" through, and
    //    `oms_string_to_double_unlocalize ("")` is 0. So a bare name loads as that name with BOTH
    //    arguments zero, and an unrecognised bare name reaches `oms_dist_load`'s
    //    `constant (arg0)` fallback -- `NONE` is `constant (0)` there, where this used to be a
    //    parse failure that `DistAttr::load` read as "this attribute has no distribution".
    //  * An EMPTY string is the one input that decomposes to nothing: `input_arg_count == 0` takes
    //    the nil-handle arm at `:164-167`, which `:239-246` turns into `op_sim_end`.
    //  * A missing closing parenthesis is not an error: "exponential (1.0" decomposes to the same
    //    two tokens as "exponential (1.0)".
    if (s.empty()) return kp_fail(KpError::InvalidArgument);
    const auto lp = s.find('(');
    DistString out;
    if (lp == std::string_view::npos) {
        out.name = s;
        return out;
    }
    const auto rp = s.rfind(')');
    out.name = trim(s.substr(0, lp));
    std::string_view args =
        (rp != std::string_view::npos && rp > lp) ? s.substr(lp + 1, rp - lp - 1) : s.substr(lp + 1);
    while (!args.empty() && out.count < 2) {
        const auto comma = args.find(',');
        std::string_view tok = trim(comma == std::string_view::npos ? args : args.substr(0, comma));
        if (tok.empty()) return kp_fail(KpError::InvalidArgument);
        double v = 0;
        auto r = std::from_chars(tok.data(), tok.data() + tok.size(), v);
        if (r.ec != std::errc{} || r.ptr != tok.data() + tok.size()) return kp_fail(KpError::InvalidArgument);
        out.arg[out.count++] = v;
        if (comma == std::string_view::npos) break;
        args.remove_prefix(comma + 1);
    }
    return out;
}
}  // namespace

namespace {
// `scripted (file)` never reaches op_dist_load: the reference tests the name in
// `oms_dist_load_from_string` and `oms_dist_scaled_load_from_string`
// (oms_dist_support.ex.c:298-310) and routes it to `oms_dist_load_from_file (:420-484)`, which
// reads the file with `op_prg_gdf_read` and converts each element with
// `oms_string_to_double_unlocalize`. The table it builds IS the distribution; `netlab::rng`
// carries the playback (`Kind::Scripted`, cyclic, consuming no draw). Exactly one argument, as
// `dist_arg_count == 1` at :301; anything else leaves the reference's handle nil.
//
// Not scaled: `oms_dist_scaled_load_from_string` routes `scripted` to the same
// `oms_dist_load_from_file` with no factor at all (:308), so a traffic-scaling factor does not
// touch a scripted attribute. That asymmetry is the reference's.
std::optional<std::string_view> scripted_file_name(std::string_view text) {
    const std::string_view s = trim(text);
    const auto lp = s.find('(');
    if (lp == std::string_view::npos) return std::nullopt;
    if (lower(trim(s.substr(0, lp))) != "scripted") return std::nullopt;
    const auto rp = s.rfind(')');
    std::string_view arg =
        (rp != std::string_view::npos && rp > lp) ? s.substr(lp + 1, rp - lp - 1) : s.substr(lp + 1);
    if (arg.find(',') != std::string_view::npos) return std::nullopt;  // more than one argument
    arg = trim(arg);
    if (arg.empty()) return std::nullopt;
    return arg;
}

KpResult<rng::Distribution> load_scripted(std::string_view file_name) {
    auto lines = op_prg_gdf_read(file_name);
    if (!lines) return kp_fail(lines.error());
    rng::PdfSpec spec;
    spec.name = "scripted";
    spec.params.reserve(lines->size());
    for (const std::string& l : *lines) {
        const std::string_view t = trim(l);
        double v = 0;
        auto r = std::from_chars(t.data(), t.data() + t.size(), v);
        if (r.ec != std::errc{}) return kp_fail(KpError::InvalidArgument);
        spec.params.push_back(v);
    }
    auto d = rng::Distribution::create(spec);
    if (!d) return kp_fail(KpError::InvalidArgument);
    return std::move(*d);
}
}  // namespace

KpResult<rng::Distribution> op_dist_load_from_string(std::string_view text) {
    if (auto f = scripted_file_name(text)) return load_scripted(*f);
    auto p = split_dist_string(text);
    if (!p) return kp_fail(p.error());
    return op_dist_load(p->name, p->arg[0], p->arg[1]);
}

// Traffic scaling, as `oms_dist_scaled_load_from_string` does it (oms_dist_support.ex.c:336-358):
// the FIRST argument is multiplied by the factor and the distribution is RELOADED with it. The
// second argument is multiplied too, but only for `uniform` and `uniform_int`, and only when the
// string carried one.
//
// That is not the same as multiplying the outcome, which is what this tree did until 2026-12-20
// (finding N5). The two agree for every form whose arg0 is a pure scale -- constant, exponential,
// poisson, gamma(scale,shape), erlang(scale,shape), pareto(location,shape) -- and for uniform and
// uniform_int, whose second argument the reference scales as well. They part for every other
// two-argument form:
//   normal(mean,variance)     the mean scales, the variance does not, so the sd is unscaled
//   lognormal(mean,variance)  the same, on the moments of the outcome
//   triangular(min,max)       only min scales, so the mode and the width move
//   weibull(shape,scale)      the SHAPE scales, which changes the shape of the distribution
//   binomial(n,p)             n scales, p does not
// The factor passed by every call site in the reference is 1/scaling_factor
// (gna_email_mgr.pr.c:185-186, gna_ftp_mgr.pr.c:195, gna_print_mgr.pr.c:193,
// gna_http_mgr.pr.c:1408, gna_rlogin_mgr.pr.c:660, gna_database_mgr.pr.c:774,
// gna_video_calling_mgr.pr.c:828, gna_video_called_mgr.pr.c:1120), always on an interarrival
// attribute.
//
// Draw count and order are untouched: the distribution kind is the same, so the sampler consumes
// the same draws. Only the parameters it consumes them with change. A factor of exactly 1 is the
// identity on every argument, so an unscaled scenario is bit-identical.
KpResult<rng::Distribution> op_dist_scaled_load_from_string(std::string_view text, double factor) {
    if (auto f = scripted_file_name(text)) return load_scripted(*f);
    auto p = split_dist_string(text);
    if (!p) return kp_fail(p.error());
    const std::string n = lower(trim(p->name));
    const double a0 = p->arg[0] * factor;
    const double a1 = ((n == "uniform" || n == "uniform_int") && p->count >= 2) ? p->arg[1] * factor : p->arg[1];
    return op_dist_load(p->name, a0, a1);
}

KpResult<double> op_dist_outcome(const rng::Distribution& d) {
    NETLAB_KP_CTX(m);
    auto p = current_process(m);
    if (!p) return kp_fail(p.error());
    return d.sample((*p)->rng());
}
KpResult<double> op_dist_uniform(double limit) {
    NETLAB_KP_CTX(m);
    auto p = current_process(m);
    if (!p) return kp_fail(p.error());
    return rng::uniform_real((*p)->rng(), 0.0, limit);
}
KpResult<double> op_dist_exponential(double mean) {
    NETLAB_KP_CTX(m);
    auto p = current_process(m);
    if (!p) return kp_fail(p.error());
    return rng::exponential((*p)->rng(), mean);
}
void op_dist_unload(rng::Distribution&) {}
// ---- the qwait estimator ---------------------------------------------------------------------
//
// Ported from the reference's own code. The kernel's `prim_dist_qwait_estimate` is not in the
// extracted model library, but `utilities/oms/oms_bgutil.ex.c:9340-9719` holds
// `oms_bgutil_qwait_estimate`, which IS that procedure with four bgutil extras bolted on: the
// routed-bgutil arrival list, `oms_bgutil_next_job_size_compute`, and the
// `static_bgutil_scaling_factor` switch that chooses between them and the handle's callbacks.
// This is that procedure with the `static_bgutil_scaling_factor == OMSC_BGUTIL_ONLY_STATIC_BGUTIL`
// arm taken in all four places -- which is exactly the arm that uses the handle's own
// `est_job_work_proc` and `est_job_inter_arrvl_proc`, i.e. the kernel's. SERVICE_Q is the
// reference's macro at `oms_bgutil.ex.c:46-48`.
namespace {
// `MAX (initial_work_in_q - time_interval, 0)`, in the reference's own words at
// oms_bgutil.ex.c:44-48.
double service_q(double initial_work_in_q, double time_interval) {
    return time_interval >= initial_work_in_q ? 0.0 : initial_work_in_q - time_interval;
}
}  // namespace

KpResult<Qwhandle> op_dist_qwait_gg1_handle_create(double est_start_time,
                                                   QwaitJobWorkProc est_job_work_proc,
                                                   QwaitJobInterArrvlProc est_job_inter_arrvl_proc,
                                                   QwaitLongIntervalWorkProc long_interval_work_proc,
                                                   double pre_existing_work, int long_interval_ia_num,
                                                   int long_interval_single_job_num) {
    // The three callbacks are what the estimator IS; a null one would be a crash inside the
    // mini-sim rather than a refused handle. `SIMC_DIST_QWAIT_HANDLE_INVALID` exists in the
    // reference for exactly this -- "used to ensure that qwait handle was created properly",
    // p_dist_type.h:48-49 -- so a rejected create leaves the handle at Invalid and
    // op_dist_qwait_estimate refuses it.
    if (est_job_work_proc == nullptr || est_job_inter_arrvl_proc == nullptr ||
        long_interval_work_proc == nullptr)
        return kp_fail(KpError::InvalidArgument);
    if (!std::isfinite(est_start_time) || !std::isfinite(pre_existing_work) || pre_existing_work < 0)
        return kp_fail(KpError::InvalidArgument);
    Qwhandle h;
    h.est_start_time = est_start_time;
    h.residual_work_in_q = pre_existing_work;
    // The first call services the queue over [prev_est_end_time, est_start_time), so the handle
    // must start with both at the creation time; the two call sites in the library create at the
    // time estimation begins (oms_bkg_util.ex.c:364-367, oms_bgutil.ex.c:7450-7456).
    h.prev_est_end_time = est_start_time;
    h.est_job_work_proc = est_job_work_proc;
    h.est_job_inter_arrvl_proc = est_job_inter_arrvl_proc;
    h.long_interval_work_proc = long_interval_work_proc;
    h.long_interval_ia_num = long_interval_ia_num;
    h.long_interval_single_job_num = long_interval_single_job_num;
    h.status = QwaitStatus::New;
    return h;
}

KpResult<double> op_dist_qwait_estimate(double est_end_time, double est_job_arrival_rate,
                                        void* est_job_work_proc_state, double new_work,
                                        bool outgoing_traffic, double processed_work, Qwhandle& h) {
    if (h.status == QwaitStatus::Invalid) return kp_fail(KpError::InvalidArgument);
    if (!std::isfinite(est_end_time) || !std::isfinite(est_job_arrival_rate) ||
        !std::isfinite(new_work) || !std::isfinite(processed_work) || est_job_arrival_rate < 0)
        return kp_fail(KpError::InvalidArgument);

    double long_interval_work = 0.0;
    double est_job_interarrival_time = 0.0;

    if (h.residual_work_in_q > processed_work)
        h.residual_work_in_q -= processed_work;
    else
        h.residual_work_in_q = 0;

    if (est_job_arrival_rate == 0.0) {
        // No estimation jobs at all: service, absorb the new external work, and reset to New so
        // that the next non-zero-rate call generates a fresh first arrival.
        if (outgoing_traffic)
            h.residual_work_in_q =
                service_q(h.residual_work_in_q, est_end_time - h.prev_est_end_time);
        h.residual_work_in_q += new_work;
        h.prev_est_end_time = est_end_time;
        h.est_start_time = est_end_time;
        h.status = QwaitStatus::New;
        return 0.0;
    }
    const double est_job_mean_interarrival_time = 1 / est_job_arrival_rate;

    if (est_end_time - h.prev_est_end_time >
        h.long_interval_ia_num * est_job_mean_interarrival_time) {
        const double long_interval_start_time = h.prev_est_end_time;
        const double long_interval_end_time =
            est_end_time - (h.long_interval_single_job_num * est_job_mean_interarrival_time);
        long_interval_work = h.long_interval_work_proc(est_job_work_proc_state,
                                                       long_interval_start_time,
                                                       long_interval_end_time, h.residual_work_in_q);
        if (!std::isfinite(long_interval_work)) return kp_fail(KpError::InvalidArgument);
        h.est_start_time = long_interval_end_time;
        h.status = QwaitStatus::New;
    }

    if (h.status == QwaitStatus::New) {
        const double ia = h.est_job_inter_arrvl_proc(est_job_work_proc_state, est_job_arrival_rate,
                                                     h.est_start_time);
        if (!std::isfinite(ia) || ia < 0) return kp_fail(KpError::InvalidArgument);
        h.est_start_time += ia;
        h.status = QwaitStatus::Used;
    }

    if (h.est_start_time > est_end_time) {
        // The next estimation arrival is past the end of the interval: no mini-sim is needed.
        if (outgoing_traffic)
            h.residual_work_in_q =
                service_q(h.residual_work_in_q, est_end_time - h.prev_est_end_time);
        h.residual_work_in_q += new_work + long_interval_work;
        h.prev_est_end_time = est_end_time;
        return long_interval_work;
    }
    h.residual_work_in_q = service_q(h.residual_work_in_q, h.est_start_time - h.prev_est_end_time);

    double mini_sim_time = h.est_start_time;
    double total_work_in_q = h.residual_work_in_q + long_interval_work;

    while (mini_sim_time < est_end_time) {
        if (outgoing_traffic) total_work_in_q = service_q(total_work_in_q, est_job_interarrival_time);
        const double est_job_work =
            h.est_job_work_proc(est_job_work_proc_state, mini_sim_time + total_work_in_q);
        if (!std::isfinite(est_job_work) || est_job_work < 0) return kp_fail(KpError::InvalidArgument);
        total_work_in_q += est_job_work;
        est_job_interarrival_time =
            h.est_job_inter_arrvl_proc(est_job_work_proc_state, est_job_arrival_rate, mini_sim_time);
        // DEVIATION, and it is a refusal rather than a faithful reproduction: the reference's loop
        // has no guard, so a job_inter_arrvl_proc returning 0 spins forever inside the kernel. A
        // non-advancing interarrival time is refused here instead.
        if (!std::isfinite(est_job_interarrival_time) || est_job_interarrival_time <= 0)
            return kp_fail(KpError::InvalidArgument);
        mini_sim_time += est_job_interarrival_time;
    }

    const double prev_est_job_arrival_time = mini_sim_time - est_job_interarrival_time;
    if (outgoing_traffic)
        total_work_in_q = service_q(total_work_in_q, est_end_time - prev_est_job_arrival_time);

    const double residual_work_in_q_remaining =
        outgoing_traffic ? service_q(h.residual_work_in_q, est_end_time - h.est_start_time)
                         : h.residual_work_in_q;

    const double est_work_in_q = total_work_in_q - residual_work_in_q_remaining;
    h.est_start_time = mini_sim_time;
    h.prev_est_end_time = est_end_time;
    h.residual_work_in_q = total_work_in_q + new_work;
    return est_work_in_q;
}

KpResult<double> op_dist_qwait_est(double est_end_time, double est_job_arrival_rate,
                                   void* est_job_work_proc_state, double new_work, Qwhandle& h) {
    return op_dist_qwait_estimate(est_end_time, est_job_arrival_rate, est_job_work_proc_state,
                                  new_work, true, 0.0, h);
}

// ---- subqueues -------------------------------------------------------------------------------

namespace {
KpResult<Subqueue*> subq_of(ProcessorModule* m, int subq) {
    if (subq < 0 || static_cast<std::size_t>(subq) >= m->subqueues().size()) return kp_fail(KpError::InvalidSubqueue);
    return &m->subqueues()[static_cast<std::size_t>(subq)];
}
}  // namespace

KpResult<QIns> op_subq_pk_insert(int subq, packet::Packet pk, std::int32_t pos) {
    NETLAB_KP_CTX(m);
    auto q = subq_of(m, subq);
    if (!q) return kp_fail(q.error());
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    const double prio = pos == OPC_QPOS_PRIO ? pk.attrs().priority : 0.0;
    const QIns r = (*q)->insert(std::move(pk), pos, prio, m->now());
    // The kernel's own `queue.queue size (packets)`: a refused insertion changes nothing and
    // writes nothing (finding W51).
    if (r == QIns::Ok) m->queue_stat_inserted(m->now());
    return r;
}
KpResult<packet::Packet> op_subq_pk_remove(int subq, std::int32_t pos) {
    NETLAB_KP_CTX(m);
    auto q = subq_of(m, subq);
    if (!q) return kp_fail(q.error());
    // Read before the entry is gone: what `queue.queuing delay (sec)` carries (finding W51).
    const auto since = (*q)->insert_time(pos);
    auto pk = (*q)->remove(pos, m->now());
    if (pk && since) m->queue_stat_removed(m->now(), (m->now() - *since).seconds());
    return pk;
}
KpResult<const packet::Packet*> op_subq_pk_access(int subq, std::int32_t pos) {
    NETLAB_KP_CTX(m);
    auto q = subq_of(m, subq);
    if (!q) return kp_fail(q.error());
    return (*q)->access(pos);
}
KpResult<bool> op_subq_empty(int subq) {
    NETLAB_KP_CTX(m);
    auto q = subq_of(m, subq);
    if (!q) return kp_fail(q.error());
    return (*q)->empty();
}
KpStatus op_subq_flush(int subq) {
    NETLAB_KP_CTX(m);
    auto q = subq_of(m, subq);
    if (!q) return kp_fail(q.error());
    const bool held = !(*q)->empty();
    (*q)->flush(m->now());
    if (held) m->queue_stat_flushed(m->now());
    return {};
}
KpResult<double> op_subq_stat(int subq, QStat s) {
    NETLAB_KP_CTX(m);
    auto q = subq_of(m, subq);
    if (!q) return kp_fail(q.error());
    return (*q)->stat(s, m->now());
}
KpStatus op_subq_priority_set(int subq, std::int32_t pos, double priority) {
    NETLAB_KP_CTX(m);
    auto q = subq_of(m, subq);
    if (!q) return kp_fail(q.error());
    return (*q)->set_priority(pos, priority);
}
KpStatus op_subq_sort(int subq, const std::function<int(const packet::Packet&, const packet::Packet&)>& cmp) {
    NETLAB_KP_CTX(m);
    auto q = subq_of(m, subq);
    if (!q) return kp_fail(q.error());
    return (*q)->sort(cmp);
}
KpResult<bool> op_q_empty() {
    NETLAB_KP_CTX(m);
    if (m->subqueues().empty()) return kp_fail(KpError::InvalidSubqueue);
    for (const auto& q : m->subqueues())
        if (!q.empty()) return false;
    return true;
}
KpStatus op_q_flush() {
    NETLAB_KP_CTX(m);
    if (m->subqueues().empty()) return kp_fail(KpError::InvalidSubqueue);
    bool held = false;
    for (auto& q : m->subqueues()) {
        held = held || !q.empty();
        q.flush(m->now());
    }
    if (held) m->queue_stat_flushed(m->now());
    return {};
}
KpResult<double> op_q_stat(QStat s) {
    NETLAB_KP_CTX(m);
    const auto& qs = m->subqueues();
    if (qs.empty()) return kp_fail(KpError::InvalidSubqueue);
    const SimTime now = m->now();
    switch (s) {
        case QStat::PkSizeMax:
        case QStat::BitSizeMax:
        case QStat::DelayMax: {
            double v = 0;
            for (const auto& q : qs) v = std::max(v, q.stat(s, now));
            return v;
        }
        case QStat::Delay: {
            // weighted by the number of delay samples, not by PkRemoved: flushed packets are
            // removals but never delay samples
            double sum = 0, n = 0;
            for (const auto& q : qs) {
                const double k = static_cast<double>(q.delay_samples());
                sum += q.stat(QStat::Delay, now) * k;
                n += k;
            }
            return n > 0 ? sum / n : 0.0;
        }
        case QStat::Util: {
            double v = 0;
            for (const auto& q : qs) v += q.stat(s, now);
            return v / static_cast<double>(qs.size());
        }
        default: {
            double v = 0;
            for (const auto& q : qs) v += q.stat(s, now);
            return v;
        }
    }
}

// ---- declared-only families --------------------------------------------------------------------

// ---- segmentation and reassembly ---------------------------------------------------------------

namespace {
KpResult<SarBuffer*> sar_live(const Sbhandle& h) {
    if (!h || h->destroyed()) return kp_fail(KpError::InvalidHandle);
    return h.get();
}
}  // namespace

KpResult<Sbhandle> op_sar_buf_create(SarBufType type, unsigned options) {
    NETLAB_KP_CTX(m);
    (void)m;
    return std::make_shared<SarBuffer>(type, options);
}
KpStatus op_sar_buf_destroy(const Sbhandle& h) {
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    (*b)->destroy();
    return {};
}
KpStatus op_sar_buf_options_set(const Sbhandle& h, unsigned options, double timeout_seconds) {
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    (*b)->set_options(options, SimTime::from_seconds(timeout_seconds));
    return {};
}
KpResult<double> op_sar_buf_size(const Sbhandle& h) {
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    return static_cast<double>((*b)->size_bits());
}
bool op_sar_pk_is_segment(const packet::Packet& pk) { return SarBuffer::is_segment(pk); }
KpStatus op_sar_segbuf_pk_insert(const Sbhandle& h, packet::Packet pk, packet::PacketId id) {
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    return (*b)->pk_insert(std::move(pk), id);
}

namespace {
KpResult<packet::Packet> sar_seg_take(const Sbhandle& h, std::uint64_t bits, bool peek) {
    NETLAB_KP_CTX(m);
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    auto fmt = SarBuffer::segment_format(m->network().formats());
    if (!fmt) return kp_fail(fmt.error());
    auto seg = (*b)->seg_take(bits, peek, *fmt, m->network().packet_ids(m->partition()), m->now());
    if (!seg) return kp_fail(seg.error());
    // A segment is a packet the buffer creates when it is taken out: it carries that time and
    // this module, not the stamp of the packet it holds (the reference probe's C2 and D1, W65).
    seg->attrs_mut().creator = m->objid();
    seg->attrs_mut().stamp_owner = m->objid();
    seg->attrs_mut().stamp_time = m->now();
    return seg;
}
}  // namespace

KpResult<packet::Packet> op_sar_srcbuf_seg_remove(const Sbhandle& h, std::uint64_t bits) {
    return sar_seg_take(h, bits, false);
}
KpResult<packet::Packet> op_sar_srcbuf_seg_access(const Sbhandle& h, std::uint64_t bits) {
    return sar_seg_take(h, bits, true);
}
KpStatus op_sar_srcbuf_bits_flush(const Sbhandle& h, std::uint64_t first_bit,
                                  std::uint64_t num_bits) {
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    return (*b)->bits_flush(first_bit, num_bits);
}
KpStatus op_sar_rsmbuf_seg_insert(const Sbhandle& h, const packet::Packet& seg) {
    NETLAB_KP_CTX(m);
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    return (*b)->seg_insert(seg, m->now());
}
KpResult<packet::Packet> op_sar_rsmbuf_pk_remove(const Sbhandle& h) {
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    return (*b)->pk_remove();
}
KpResult<std::vector<SarBitrange>> op_sar_seg_bitrange_list_get(const packet::Packet& seg) {
    return SarBuffer::bitranges(seg);
}
KpStatus op_sar_bitrange_print(const SarBitrange& range) {
    NETLAB_KP_CTX(m);
    m->network().log_at(*m, m->hname() + ":   bitrange: label " + std::to_string(range.label) + ", start bit " +
                                std::to_string(range.start_bit) + ", count " + std::to_string(range.count) +
                                ", packet size " + std::to_string(range.pk_size));
    return {};
}
KpResult<std::size_t> op_sar_rsmbuf_pk_count(const Sbhandle& h) {
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    return (*b)->pk_count();
}
KpResult<std::size_t> op_sar_rsmbuf_pk_flush(const Sbhandle& h, double age_seconds) {
    NETLAB_KP_CTX(m);
    auto b = sar_live(h);
    if (!b) return kp_fail(b.error());
    return (*b)->pk_flush(SimTime::from_seconds(age_seconds), m->now());
}
KpResult<int> op_anim_macro_create() { return OPC_ANIM_ID_NIL; }
KpStatus op_anim_macro_close() { return {}; }
KpStatus op_apptrack_create() { return kp_fail(KpError::Unimplemented); }
KpStatus op_apptrack_destroy() { return kp_fail(KpError::Unimplemented); }
KpStatus op_radio_txch_rxgroup_get() { return kp_fail(KpError::Unimplemented); }
KpStatus op_radio_txch_rxgroup_set() { return kp_fail(KpError::Unimplemented); }
KpStatus op_rte_topo_print() { return kp_fail(KpError::Unimplemented); }
KpStatus op_tbl_modulation_get() { return kp_fail(KpError::Unimplemented); }
KpStatus op_tbl_pat_gain() { return kp_fail(KpError::Unimplemented); }
KpStatus op_td_get_dbl() { return kp_fail(KpError::Unimplemented); }
KpStatus op_td_get_int() { return kp_fail(KpError::Unimplemented); }
// The External System Interface, refused by name; see kp.hpp.
KpStatus op_esys_interface_value_get() { return kp_fail(KpError::Unimplemented); }
KpStatus op_esys_interface_value_set() { return kp_fail(KpError::Unimplemented); }
KpStatus op_esys_interface_array_get() { return kp_fail(KpError::Unimplemented); }
KpStatus op_esys_interface_array_set() { return kp_fail(KpError::Unimplemented); }
KpStatus op_esys_interface_vector_get() { return kp_fail(KpError::Unimplemented); }
KpStatus op_esys_interface_vector_set() { return kp_fail(KpError::Unimplemented); }
KpStatus op_intrpt_esys_interface() { return kp_fail(KpError::Unimplemented); }

#undef NETLAB_KP_CTX

}  // namespace netlab::process::kp
