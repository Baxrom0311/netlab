#include "netlab/packet/packet.hpp"

#include <cstring>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "netlab/packet/bitio.hpp"

namespace netlab::packet {

struct Packet::Body {
    Body(std::pmr::memory_resource* r, PacketId i, SimTime t, std::shared_ptr<const Format> f)
        : id(i), ctime(t), rec(std::move(f), r) {}
    Body(const Body&) = default;  // Record's copy ctor keeps the source's memory resource

    PacketId id;
    PacketId parent = 0;
    // The ROOT of the copy tree: a fresh packet is its own root and every copy inherits the
    // value unchanged, so two packets several copies apart still agree. Set in `create` and in
    // `decode`, never in `clone`. Finding K9.
    PacketId tree = 0;
    SimTime ctime;
    Record rec;
    std::optional<std::uint64_t> abstract;
    std::uint64_t bulk = 0;
    std::optional<Packet> payload;
    std::optional<Ici> ici;
    Attrs attrs;
    bool tracing = false;
    std::vector<TraceEntry> trace;
};

static std::pmr::memory_resource* res_of(PacketPool* p) {
    return p ? p->resource() : std::pmr::get_default_resource();
}

Packet Packet::create(PacketIdGenerator& ids, SimTime now, std::shared_ptr<const Format> fmt, PacketPool* pool) {
    Packet p;
    auto* r = res_of(pool);
    p.body_ = std::allocate_shared<Body>(std::pmr::polymorphic_allocator<Body>(r), r, ids.next(), now, std::move(fmt));
    // Finding W65: the reference's kernel stamps a packet when it creates it, so one nothing
    // stamped reads its creation time (sim/tools/opnet/probes/w65-pk-stamp/run.txt, A1 and C1).
    // The stamping module is the creating one; this layer does not know it, the KP that creates
    // the packet sets it (process/src/kp.cpp).
    p.body_->attrs.stamp_time = now;
    return p;
}

Packet Packet::abstract(PacketIdGenerator& ids, SimTime now, std::uint64_t size_bits, PacketPool* pool) {
    Packet p = create(ids, now, nullptr, pool);
    // An unformatted packet has no fields, so in the reference its whole size IS its bulk size and
    // `op_pk_bulk_size_get` on one returns that size. Carrying it in `bulk` rather than in the
    // structural override is what makes that true here as well (finding K4).
    p.body_->bulk = size_bits;
    return p;
}

void Packet::detach() {
    if (body_.use_count() > 1) {
        auto* r = body_->rec.resource();
        body_ = std::allocate_shared<Body>(std::pmr::polymorphic_allocator<Body>(r), *body_);
    }
}

PacketId Packet::id() const { return body_->id; }
PacketId Packet::parent_id() const { return body_->parent; }
PacketId Packet::tree_id() const { return body_->tree ? body_->tree : body_->id; }
SimTime Packet::creation_time() const { return body_->ctime; }
const std::shared_ptr<const Format>& Packet::format() const { return body_->rec.format(); }
const Record& Packet::rec() const { return body_->rec; }
const Attrs& Packet::attrs() const { return body_->attrs; }
Attrs& Packet::attrs_mut() {
    detach();
    return body_->attrs;
}
Record& Packet::rec_mut() {
    detach();
    return body_->rec;
}

Packet Packet::clone(PacketIdGenerator& ids) const {
    Packet c = *this;
    c.detach();  // private body; field values and payload stay COW-shared where possible
    c.body_->parent = body_->id;
    // Finding K9: the copy tree's ROOT, inherited rather than recomputed, so a copy of a copy
    // still names the original and not its immediate parent.
    c.body_->tree = tree_id();
    c.body_->id = ids.next();
    return c;
}

std::uint64_t Packet::structural_size_bits() const {
    return body_->abstract ? *body_->abstract : body_->rec.size_bits();
}
std::uint64_t Packet::own_size_bits() const { return structural_size_bits() + body_->bulk; }
std::uint64_t Packet::bulk_size() const { return body_->bulk; }
void Packet::set_bulk_size(std::uint64_t bits) {
    detach();
    body_->bulk = bits;
}
std::uint64_t Packet::size_bits() const {
    std::uint64_t total = 0;  // iterative: nesting depth must not consume stack
    for (const Packet* p = this; p; p = p->payload()) total += p->own_size_bits();
    return total;
}
void Packet::set_abstract_size(std::optional<std::uint64_t> bits) {
    detach();
    body_->abstract = bits;
}
std::optional<std::uint64_t> Packet::abstract_size() const { return body_->abstract; }

void Packet::encapsulate(Packet inner) {
    detach();
    // An empty handle carries no packet: treat it as "no payload" rather than storing a null body.
    if (!inner.valid()) {
        body_->payload.reset();
        return;
    }
    body_->payload = std::move(inner);
}
const Packet* Packet::payload() const { return body_->payload ? &*body_->payload : nullptr; }
Packet* Packet::payload_mut() {
    if (!body_->payload) return nullptr;
    detach();
    return &*body_->payload;
}
std::optional<Packet> Packet::decapsulate() {
    if (!body_->payload) return std::nullopt;
    detach();
    std::optional<Packet> p = std::move(body_->payload);
    body_->payload.reset();
    return p;
}
std::size_t Packet::depth() const {
    std::size_t d = 0;
    for (const Packet* p = payload(); p; p = p->payload()) ++d;
    return d;
}

void Packet::set_ici(Ici ici) {
    detach();
    body_->ici = std::move(ici);
}
const Ici* Packet::ici() const { return body_->ici ? &*body_->ici : nullptr; }
Ici* Packet::ici_mut() {
    if (!body_->ici) return nullptr;
    detach();
    return &*body_->ici;
}
void Packet::clear_ici() {
    detach();
    body_->ici.reset();
}

void Packet::enable_trace(bool on) {
    detach();
    body_->tracing = on;
}
bool Packet::tracing() const { return body_->tracing; }
void Packet::add_trace(SimTime now, std::string what) {
    if (!body_->tracing) return;
    detach();
    body_->trace.push_back({now, std::move(what)});
}
const std::vector<TraceEntry>& Packet::trace() const { return body_->trace; }

// ---- serialization -------------------------------------------------------------------------

Status Packet::serialize_into(BitWriter& w) const {
    const Body& b = *body_;
    if (b.abstract) return fail(Errc::not_serializable, "packet has an abstract size override");
    // Unstructured bulk is a size with no content, so there is nothing to write for it. Before
    // 2026-12-18 an unformatted packet carried its size in the override above and was caught
    // there; it now carries it as bulk (finding K4).
    if (b.bulk != 0) return fail(Errc::not_serializable, "packet carries unstructured bulk");
    // A numbered field outside the format has no place in the format's bit layout: a decoder
    // handed only the format could not know it was there. Finding K7.
    if (!b.rec.sparse().empty())
        return fail(Errc::not_serializable, "packet carries numbered fields outside its format");
    // Nor has a field this packet resized: the layout is the format's widths.
    if (b.rec.has_resized_fields())
        return fail(Errc::not_serializable, "packet sets the size of a field its format declares");
    if (b.rec.format()) {
        const Format& f = *b.rec.format();
        if (!f.serializable())
            return fail(Errc::not_serializable, "format '" + f.name() + "' has variable-width or packet fields");
        for (std::size_t i = 0; i < f.fields().size(); ++i) {
            const FieldDef& fd = f.fields()[i];
            const Value& v = b.rec.at(i);
            switch (fd.kind) {
                case FieldKind::UInt: w.put(std::get<0>(v), fd.bits); break;
                case FieldKind::Int: {
                    // A format under the reference's rule may hold a value its field cannot carry
                    // (finding K81); such a value has no wire form, so it is refused, not cut.
                    const auto x = std::get<1>(v);
                    if (f.integers_hold_any_value() && fd.bits != 0 && fd.bits < 64 &&
                        (x < -(std::int64_t{1} << (fd.bits - 1)) || x >= (std::int64_t{1} << (fd.bits - 1))))
                        return fail(Errc::not_serializable, "field '" + fd.name + "' holds a value wider than its size");
                    w.put(static_cast<std::uint64_t>(x), fd.bits);
                    break;
                }
                case FieldKind::Double: {
                    std::uint64_t u;
                    double d = std::get<2>(v);
                    std::memcpy(&u, &d, sizeof u);
                    w.put(u, 64);
                    break;
                }
                case FieldKind::String: {
                    const auto& s = std::get<3>(v);
                    for (char c : s) w.put(static_cast<unsigned char>(c), 8);
                    for (std::size_t k = s.size(); k < fd.bits / 8; ++k) w.put(0, 8);
                    break;
                }
                case FieldKind::Bytes: {
                    const auto& s = std::get<4>(v);
                    w.put_bytes(s);
                    for (std::size_t k = s.size(); k < fd.bits / 8; ++k) w.put(0, 8);
                    break;
                }
                case FieldKind::Packet: return fail(Errc::not_serializable, "packet field");
                case FieldKind::Struct: return fail(Errc::not_serializable, "structure field");
            }
        }
    }
    if (b.payload) return b.payload->serialize_into(w);
    return {};
}

Result<Bytes> Packet::to_bytes() const {
    BitWriter w;
    if (auto r = serialize_into(w); !r) return std::unexpected(r.error());
    return w.take();
}

Result<Packet::Decoded> Packet::from_bytes(std::shared_ptr<const Format> fmt, std::span<const std::byte> data,
                                           PacketIdGenerator& ids, SimTime now, std::size_t bit_offset,
                                           PacketPool* pool) {
    if (!fmt) return fail(Errc::invalid_argument, "null format");
    if (!fmt->serializable()) return fail(Errc::not_serializable, "format '" + fmt->name() + "' is not serializable");
    if (bit_offset > data.size() * 8) return fail(Errc::truncated, "bit offset beyond input");
    // Length check first, so no id is consumed on failure.
    if (data.size() * 8 - bit_offset < *fmt->fixed_bits()) return fail(Errc::truncated, "input shorter than format");
    BitReader r(data, bit_offset);
    Packet p = create(ids, now, fmt, pool);
    Record& rec = p.body_->rec;
    for (std::size_t i = 0; i < fmt->fields().size(); ++i) {
        const FieldDef& fd = fmt->fields()[i];
        Status st;
        switch (fd.kind) {
            case FieldKind::UInt: {
                auto v = r.get(fd.bits);
                if (!v) return std::unexpected(v.error());
                st = rec.set_at(i, Value{std::in_place_index<0>, *v});
                break;
            }
            case FieldKind::Int: {
                auto v = r.get(fd.bits);
                if (!v) return std::unexpected(v.error());
                std::uint64_t u = *v;
                if (fd.bits < 64 && ((u >> (fd.bits - 1)) & 1u)) u |= ~std::uint64_t{0} << fd.bits;  // sign-extend
                st = rec.set_at(i, Value{std::in_place_index<1>, static_cast<std::int64_t>(u)});
                break;
            }
            case FieldKind::Double: {
                auto v = r.get(64);
                if (!v) return std::unexpected(v.error());
                double d;
                std::uint64_t u = *v;
                std::memcpy(&d, &u, sizeof d);
                st = rec.set_at(i, Value{std::in_place_index<2>, d});
                break;
            }
            case FieldKind::String:
            case FieldKind::Bytes: {
                Bytes raw;
                raw.reserve(fd.bits / 8);
                for (unsigned k = 0; k < fd.bits / 8; ++k) {
                    auto v = r.get(8);
                    if (!v) return std::unexpected(v.error());
                    raw.push_back(static_cast<std::byte>(*v));
                }
                if (fd.kind == FieldKind::Bytes) {
                    st = rec.set_at(i, Value{std::in_place_index<4>, std::move(raw)});
                } else {
                    std::size_t n = raw.size();
                    while (n > 0 && raw[n - 1] == std::byte{0}) --n;  // fixed strings are zero padded
                    std::string s(n, '\0');
                    for (std::size_t k = 0; k < n; ++k) s[k] = static_cast<char>(raw[k]);
                    st = rec.set_at(i, Value{std::in_place_index<3>, std::move(s)});
                }
                break;
            }
            case FieldKind::Packet: return fail(Errc::not_serializable, "packet field");
            case FieldKind::Struct: return fail(Errc::not_serializable, "structure field");
        }
        if (!st) return std::unexpected(st.error());
    }
    return Decoded{std::move(p), r.bit_pos()};
}

namespace {
bool value_has_structs(const Value& v);
bool packet_has_structs(const Packet& p) {
    if (!p.valid()) return false;
    const Record& r = p.rec();
    if (r.format())
        for (std::size_t i = 0; i < r.format()->fields().size(); ++i)
            if (value_has_structs(r.at(i))) return true;
    for (const SparseField& f : r.sparse())
        if (value_has_structs(f.value)) return true;
    const Packet* inner = p.payload();
    return inner != nullptr && packet_has_structs(*inner);
}
bool value_has_structs(const Value& v) {
    if (v.index() == 6) return static_cast<bool>(std::get<6>(v).block);
    if (v.index() == 5) return std::get<5>(v) && packet_has_structs(*std::get<5>(v));
    return false;
}
// The deep copy of one value, or nullopt when it holds no structure.
std::optional<Value> deep_value(const Value& v) {
    if (!value_has_structs(v)) return std::nullopt;
    if (v.index() == 6) return Value{std::in_place_index<6>, std::get<6>(v).deep_copy()};
    Packet inner = *std::get<5>(v);
    inner.deep_copy_structs();
    return Value{std::in_place_index<5>, nested(std::move(inner))};
}
}  // namespace

void Packet::deep_copy_structs() {
    if (!packet_has_structs(*this)) return;
    const Record& r = rec();
    std::vector<std::pair<std::size_t, Value>> declared;
    if (r.format())
        for (std::size_t i = 0; i < r.format()->fields().size(); ++i)
            if (auto d = deep_value(r.at(i))) declared.emplace_back(i, std::move(*d));
    std::vector<std::tuple<std::size_t, Value, unsigned>> numbered;
    for (const SparseField& f : r.sparse())
        if (auto d = deep_value(f.value)) numbered.emplace_back(f.index, std::move(*d), f.def.bits);
    if (!declared.empty() || !numbered.empty()) {
        Record& w = rec_mut();
        for (auto& [i, v] : declared) {
            const bool was_set = w.is_set(i);
            (void)w.set_at(i, std::move(v));
            if (!was_set) w.clear_set(i);
        }
        for (auto& [i, v, bits] : numbered) (void)w.set_sparse(i, std::move(v), bits);
    }
    if (const Packet* inner = payload(); inner != nullptr && packet_has_structs(*inner))
        payload_mut()->deep_copy_structs();
}

}  // namespace netlab::packet
